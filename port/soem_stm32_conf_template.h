/*
 * soem_stm32_conf.h - per-project configuration for soem_stm32
 *
 * Copy this file to your project as "soem_stm32_conf.h" (for example into
 * Core/Inc) and edit the values. The library includes it by that name.
 */
#ifndef SOEM_STM32_CONF_H
#define SOEM_STM32_CONF_H

/* 1. HAL header of your device family */
#include "stm32f7xx_hal.h"

/* 2. The Ethernet handle created by CubeMX (eth.c) */
extern ETH_HandleTypeDef heth;
#define SOEM_STM32_ETH                heth

/* 3. A free-running 32-bit timer counting at exactly 1 MHz (TIM2 or TIM5 on F4/F7/H7).
 *    Start it with HAL_TIM_Base_Start() before calling ec_init(). */
extern TIM_HandleTypeDef htim2;
#define SOEM_STM32_US_TIMER           htim2

/* 4. PHY address on the MDIO bus (LAN8742A on all Nucleo-144 boards: 0) */
#define SOEM_STM32_PHY_ADDR           0U

/* 5. How long to wait for link and auto-negotiation at start-up */
#define SOEM_STM32_LINK_TIMEOUT_MS    5000U

/* 6. How long one frame may take to leave the MAC */
#define SOEM_STM32_TX_TIMEOUT_MS      10U

/* 7. Linker section for DMA buffers. It MUST be non-cacheable memory on
 *    Cortex-M7 (MPU region, or a non-cached SRAM). Comment out to place the
 *    buffers in ordinary RAM (only correct if the D-cache is disabled). */
#define SOEM_STM32_DMA_SECTION        ".eth_buffers"

/* 8. Size of the process-data image shared by all slaves */
#define SOEM_STM32_IOMAP_SIZE         4096U

/* 9. Log output of the port layer. Needs a printf retarget (UART). Define as
 *    do { } while (0) for silent operation. */
#include <stdio.h>
#define SOEM_STM32_LOG(...)           printf(__VA_ARGS__)

/* 10. Uncomment to also route SOEM's internal trace (EC_PRINT) to the log */
/* #define SOEM_STM32_EC_DEBUG */

#endif /* SOEM_STM32_CONF_H */
