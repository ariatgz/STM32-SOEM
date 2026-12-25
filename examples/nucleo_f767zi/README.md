# NUCLEO-F767ZI example

Reference setup used to develop and test soem_stm32. Everything below is set
in STM32CubeMX; the generated project then needs the library wired in as
described in the top-level README.

## CubeMX settings

| Block | Setting |
|---|---|
| RCC | HSE bypass (8 MHz from ST-Link), SYSCLK 216 MHz, APB1 54 MHz, APB2 108 MHz |
| ETH | RMII, PHY LAN8742A, PHY address 0, Tx descriptors 0x2007C000, Rx descriptors 0x2007C080, Rx buffer length 1524 |
| TIM2 | Prescaler 107, Period 0xFFFFFFFF, no interrupt. 108 MHz / 108 = 1 MHz, 32-bit free-running |
| TIM3 | Prescaler 107, Period 999, global interrupt enabled. 1 kHz cycle tick |
| USART3 | 115200 8N1 (ST-Link virtual COM port) |
| CORTEX_M7 | I-Cache on, D-Cache on, MPU control `MPU_HFNMI_PRIVDEF` |
| MPU region 0 | Base 0x2007C000, size 16 KB, **Sub-region disable 0x0**, TEX level 1, not cacheable, not bufferable, shareable, execute never, full access |

The sub-region mask matters. CubeMX defaults it to 0x87, which disables the
first three 2 KB slices of the region and leaves the DMA descriptors cached.
With cached descriptors `HAL_ETH_Transmit` times out and nothing is sent.

## Linker script

See `linker_eth_ram.ld`. SRAM2 is carved out of RAM and holds the
descriptors and the library's DMA buffers.

## Application code

See `main_user_code.c` for the blocks to paste into the generated `main.c`,
and `soem_stm32_conf.h` for the configuration header to copy into `Core/Inc`.

## Expected output

Board connected to a PC only (no slave):

```
=== STM32F767ZI Bare-Metal EtherCAT Master ===
[ETH] waiting for link...
[ETH] link up, 100M full-duplex
[ECAT] no slaves answered (SOEM rc -1)
EtherCAT master init failed, cyclic task idle.
```

Wireshark on the PC shows EtherCAT broadcast frames from 01:01:01:01:01:01.

Board connected to one Beckhoff EL2008 behind an EK1100:

```
[ECAT] 2 slave(s):
   1: EK1100               man 0x00000002 id 0x044C2C52  out 0 B in 0 B
   2: EL2008               man 0x00000002 id 0x07D83052  out 1 B in 0 B
[ECAT] IO mapped, expected WKC 1
[ECAT] all slaves OPERATIONAL
Cycles: 1000 | WKC: 1/1 | Errors: 0
```
