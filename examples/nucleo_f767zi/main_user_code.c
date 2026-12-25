/*
 * User-code blocks for a CubeMX generated main.c on the NUCLEO-F767ZI.
 * Paste each block between the matching USER CODE BEGIN / END markers.
 * Peripherals: ETH (RMII), TIM2 (1 MHz free-running), TIM3 (1 kHz interrupt),
 * USART3 (115200, ST-Link VCP), LD1/LD2 LEDs.
 */

/* USER CODE BEGIN Includes */
#include <stdio.h>
#include "ethercat.h"
#include "ecat_master.h"
/* USER CODE END Includes */

/* USER CODE BEGIN PV */
static volatile bool ecat_tick = false;

/* TIM3 period elapsed: 1 kHz cycle tick */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM3)
    {
        ecat_tick = true;
    }
}
/* USER CODE END PV */

/* USER CODE BEGIN 0 */
int __io_putchar(int ch)
{
    HAL_UART_Transmit(&huart3, (uint8_t *)&ch, 1, HAL_MAX_DELAY);
    return ch;
}
/* USER CODE END 0 */

/* USER CODE BEGIN 2 */
  printf("\r\n=== STM32F767ZI Bare-Metal EtherCAT Master ===\r\n");

  HAL_TIM_Base_Start(&htim2);               /* osal time base, must run before ec_init */

  if (!ecat_master_init())
  {
      printf("EtherCAT master init failed, cyclic task idle.\r\n");
  }

  HAL_TIM_Base_Start_IT(&htim3);            /* 1 kHz cycle tick */
/* USER CODE END 2 */

/* USER CODE BEGIN 3 */
    if (ecat_tick)
    {
        ecat_tick = false;
        HAL_GPIO_TogglePin(LD2_GPIO_Port, LD2_Pin);   /* 500 Hz square wave = cycle jitter probe */

        ecat_master_step();

        /* Example: blink output bit 0 of slave 1 once per second */
        uint32_t nbytes = 0;
        uint8_t *out = ecat_master_outputs(1, &nbytes);
        const ecat_status_t *st = ecat_master_get_status();
        if (out && nbytes > 0 && (st->cycle_count % 500U) == 0U)
        {
            out[0] ^= 0x01;
        }

        if ((st->cycle_count % 1000U) == 0U && st->operational)
        {
            printf("Cycles: %lu | WKC: %d/%d | Errors: %lu\r\n",
                   (unsigned long)st->cycle_count, st->last_wkc, st->expected_wkc,
                   (unsigned long)st->wkc_errors);
            if (st->last_wkc < st->expected_wkc)
            {
                ecat_master_recover();                /* blocking, so only here */
            }
        }
    }
/* USER CODE END 3 */
