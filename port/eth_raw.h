/*
 * eth_raw.h - raw Ethernet frame I/O on the STM32 HAL ETH driver
 * Part of soem_stm32 (MIT).
 */
#ifndef ETH_RAW_H
#define ETH_RAW_H

#include <stdint.h>
#include <stdbool.h>

#define ETH_RAW_MAX_FRAME_LEN 1518U

/* Bring the PHY and MAC up. Blocks until link + auto-negotiation or timeout.
 * Safe to call more than once; returns true if the MAC is running. */
bool     eth_raw_init(void);

/* Current PHY link state (reads the PHY over MDIO). */
bool     eth_raw_is_link_up(void);

/* Send one complete Ethernet frame (header included, no FCS).
 * Returns bytes sent, or -1. Blocks until the DMA has taken the frame. */
int      eth_raw_send(const uint8_t *frame, uint16_t len);

/* Copy the next received frame into buf. Returns its length, 0 if none. */
uint16_t eth_raw_recv(uint8_t *buf, uint16_t max_len);

#endif
