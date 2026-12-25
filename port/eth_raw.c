/*
 * eth_raw.c - raw Ethernet frame I/O on the STM32 HAL ETH driver (polled, no RTOS)
 * Part of soem_stm32 (MIT).
 *
 * The application configures the ETH peripheral with CubeMX (MX_ETH_Init).
 * This file adds: PHY bring-up with auto-negotiation, promiscuous filter,
 * a TX bounce buffer and an RX buffer pool for the HAL's zero-copy API.
 *
 * All DMA memory must be non-cacheable on Cortex-M7. See README.
 */
#include "eth_raw.h"
#include "soem_stm32_conf.h"
#include <string.h>

#ifndef SOEM_STM32_LOG
#define SOEM_STM32_LOG(...) do { } while (0)
#endif
#ifndef SOEM_STM32_PHY_ADDR
#define SOEM_STM32_PHY_ADDR 0U
#endif
#ifndef SOEM_STM32_LINK_TIMEOUT_MS
#define SOEM_STM32_LINK_TIMEOUT_MS 5000U
#endif
#ifndef SOEM_STM32_TX_TIMEOUT_MS
#define SOEM_STM32_TX_TIMEOUT_MS 10U
#endif
#ifdef SOEM_STM32_DMA_SECTION
#define DMA_MEM __attribute__((section(SOEM_STM32_DMA_SECTION), aligned(32)))
#else
#define DMA_MEM __attribute__((aligned(32)))
#endif

#define ETH_HANDLE (&SOEM_STM32_ETH)

/* IEEE 802.3 clause 22 registers, identical on every PHY */
#define PHYREG_BCR             0x00U
#define PHYREG_BSR             0x01U
#define PHYREG_ANAR            0x04U
#define PHYREG_ANLPAR          0x05U
#define PHYREG_BCR_AN_ENABLE   0x1000U
#define PHYREG_BCR_AN_RESTART  0x0200U
#define PHYREG_BSR_LINK_UP     0x0004U
#define PHYREG_BSR_AN_COMPLETE 0x0020U
#define PHYREG_AN_100FD        0x0100U
#define PHYREG_AN_100HD        0x0080U
#define PHYREG_AN_10FD         0x0040U

/* The RX pool holds two buffers more than there are descriptors, so the
 * buffer just handed to the application is never re-queued to the DMA
 * before eth_raw_recv() has copied it out. */
#define RX_POOL_CNT (ETH_RX_DESC_CNT + 2U)

static uint8_t  tx_buf[ETH_RAW_MAX_FRAME_LEN] DMA_MEM;
static uint8_t  rx_pool[RX_POOL_CNT][ETH_RAW_MAX_FRAME_LEN] DMA_MEM;
static uint32_t rx_pool_idx;

/* ---- HAL zero-copy RX callbacks -------------------------------------- */
#ifndef SOEM_STM32_NO_HAL_RX_CALLBACKS
void HAL_ETH_RxAllocateCallback(uint8_t **buff)
{
    *buff = rx_pool[rx_pool_idx];
    rx_pool_idx = (rx_pool_idx + 1U) % RX_POOL_CNT;
}

void HAL_ETH_RxLinkCallback(void **pStart, void **pEnd, uint8_t *buff, uint16_t Length)
{
    /* Single-buffer frames only (RxBuffLen >= 1524 in CubeMX). */
    (void)Length;
    if (*pStart == NULL)
    {
        *pStart = buff;
    }
    *pEnd = buff;
}
#endif

/* ---- PHY helpers ------------------------------------------------------ */
static uint32_t phy_read(uint32_t reg)
{
    uint32_t v = 0;
    (void)HAL_ETH_ReadPHYRegister(ETH_HANDLE, SOEM_STM32_PHY_ADDR, reg, &v);
    return v;
}

bool eth_raw_is_link_up(void)
{
    /* Link status is latched low: read twice to get the live value */
    (void)phy_read(PHYREG_BSR);
    return (phy_read(PHYREG_BSR) & PHYREG_BSR_LINK_UP) != 0U;
}

static void apply_negotiated_mode(void)
{
    ETH_MACConfigTypeDef mac = {0};
    HAL_ETH_GetMACConfig(ETH_HANDLE, &mac);

    const char *desc = "100M full-duplex (default)";
    mac.Speed      = ETH_SPEED_100M;
    mac.DuplexMode = ETH_FULLDUPLEX_MODE;

    if (phy_read(PHYREG_BSR) & PHYREG_BSR_AN_COMPLETE)
    {
        uint32_t common = phy_read(PHYREG_ANAR) & phy_read(PHYREG_ANLPAR);
        if (common & PHYREG_AN_100FD)      { desc = "100M full-duplex"; }
        else if (common & PHYREG_AN_100HD) { mac.DuplexMode = ETH_HALFDUPLEX_MODE; desc = "100M half-duplex"; }
        else if (common & PHYREG_AN_10FD)  { mac.Speed = ETH_SPEED_10M; desc = "10M full-duplex"; }
        else                            { mac.Speed = ETH_SPEED_10M; mac.DuplexMode = ETH_HALFDUPLEX_MODE; desc = "10M half-duplex"; }
    }
    HAL_ETH_SetMACConfig(ETH_HANDLE, &mac);
    SOEM_STM32_LOG("[ETH] link up, %s\r\n", desc);
}

/* ---- public API ------------------------------------------------------- */
bool eth_raw_init(void)
{
    if (ETH_HANDLE->gState == HAL_ETH_STATE_STARTED)
    {
        return true;   /* already running */
    }

    /* (re)start auto-negotiation */
    (void)HAL_ETH_WritePHYRegister(ETH_HANDLE, SOEM_STM32_PHY_ADDR, PHYREG_BCR,
                                   PHYREG_BCR_AN_ENABLE | PHYREG_BCR_AN_RESTART);

    SOEM_STM32_LOG("[ETH] waiting for link...\r\n");
    uint32_t start = HAL_GetTick();
    for (;;)
    {
        uint32_t bsr = phy_read(PHYREG_BSR);
        if ((bsr & PHYREG_BSR_LINK_UP) && (bsr & PHYREG_BSR_AN_COMPLETE))
        {
            break;
        }
        if ((HAL_GetTick() - start) > SOEM_STM32_LINK_TIMEOUT_MS)
        {
            if (bsr & PHYREG_BSR_LINK_UP)
            {
                break;   /* link but no AN result: fall back to 100M FD below */
            }
            SOEM_STM32_LOG("[ETH] link timeout, check the cable\r\n");
            return false;
        }
        HAL_Delay(10);
    }

    apply_negotiated_mode();

    /* EtherCAT replies come back with the slave's address rewritten:
     * accept everything. */
    ETH_MACFilterConfigTypeDef filter = {0};
    HAL_ETH_GetMACFilterConfig(ETH_HANDLE, &filter);
    filter.PromiscuousMode  = ENABLE;
    filter.PassAllMulticast = ENABLE;
    HAL_ETH_SetMACFilterConfig(ETH_HANDLE, &filter);

    if (HAL_ETH_Start(ETH_HANDLE) != HAL_OK)
    {
        SOEM_STM32_LOG("[ETH] HAL_ETH_Start failed (state %d)\r\n", (int)ETH_HANDLE->gState);
        return false;
    }
    return true;
}

int eth_raw_send(const uint8_t *frame, uint16_t len)
{
    if ((frame == NULL) || (len == 0U) || (len > ETH_RAW_MAX_FRAME_LEN))
    {
        return -1;
    }

    memcpy(tx_buf, frame, len);

    ETH_BufferTypeDef buf = { .buffer = tx_buf, .len = len, .next = NULL };
    ETH_TxPacketConfig cfg = {0};
    cfg.Attributes = ETH_TX_PACKETS_FEATURES_CRCPAD;
    cfg.CRCPadCtrl = ETH_CRC_PAD_INSERT;   /* MAC pads to 60 bytes and adds FCS */
    cfg.Length     = len;
    cfg.TxBuffer   = &buf;

    if (HAL_ETH_Transmit(ETH_HANDLE, &cfg, SOEM_STM32_TX_TIMEOUT_MS) != HAL_OK)
    {
        return -1;
    }
    return (int)len;
}

uint16_t eth_raw_recv(uint8_t *buf, uint16_t max_len)
{
    void *rx = NULL;
    if ((HAL_ETH_ReadData(ETH_HANDLE, &rx) != HAL_OK) || (rx == NULL))
    {
        return 0;
    }

    uint32_t len = ETH_HANDLE->RxDescList.RxDataLength;   /* filled by HAL_ETH_ReadData */
    if (len > max_len)
    {
        len = max_len;
    }
    memcpy(buf, rx, len);
    return (uint16_t)len;
}
