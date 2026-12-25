/* soem_stm32_conf.h for NUCLEO-F767ZI: ETH = heth (RMII, LAN8742A at address 0),
 * TIM2 = 1 MHz 32-bit free-running timer, DMA buffers in SRAM2 (.eth_buffers). */
#ifndef SOEM_STM32_CONF_H
#define SOEM_STM32_CONF_H

#include "stm32f7xx_hal.h"
#include <stdio.h>

extern ETH_HandleTypeDef heth;
extern TIM_HandleTypeDef htim2;

#define SOEM_STM32_ETH                heth
#define SOEM_STM32_US_TIMER           htim2
#define SOEM_STM32_PHY_ADDR           0U
#define SOEM_STM32_LINK_TIMEOUT_MS    5000U
#define SOEM_STM32_TX_TIMEOUT_MS      10U
#define SOEM_STM32_DMA_SECTION        ".eth_buffers"
#define SOEM_STM32_IOMAP_SIZE         4096U
#define SOEM_STM32_LOG(...)           printf(__VA_ARGS__)
/* #define SOEM_STM32_EC_DEBUG */

#endif
