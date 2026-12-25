# soem_stm32

Bare-metal port of [SOEM](https://github.com/OpenEtherCATsociety/SOEM) (Simple
Open EtherCAT Master) for STM32 microcontrollers with the ST HAL Ethernet
driver. No RTOS, no lwIP, no dynamic allocation in the cyclic path.

Developed and tested on the NUCLEO-F767ZI (Cortex-M7, LAN8742A PHY). Any STM32
with the HAL ETH peripheral and a 32-bit timer should work with a different
`soem_stm32_conf.h`.

## What you get

```
soem/      SOEM 1.4.0 core, unmodified          (GPL v2 with linking exception)
port/      STM32 port + small application layer (MIT)
  osal.*            time base and timers on a 1 MHz hardware timer
  oshw.*, nicdrv.*  SOEM NIC driver on top of eth_raw
  eth_raw.*         raw frames on HAL ETH: PHY bring-up, TX, polled RX
  ecat_master.*     init to OP, cyclic step, WKC stats, recovery, IO access
  soem_stm32_conf_template.h
examples/  reference CubeMX settings and user code for the NUCLEO-F767ZI
```

The full SOEM API (`ec_*` functions, `ec_slave[]`, CoE, FoE, DC) is available.
`ecat_master.*` is a convenience layer for the common case; use SOEM directly
when you need more.

## Quick start

1. **Create the CubeMX project.** Enable ETH (RMII or MII), one 32-bit timer
   at 1 MHz free-running (TIM2 or TIM5), a UART for logs, and on Cortex-M7
   the MPU region that makes your DMA memory non-cacheable. The
   `examples/nucleo_f767zi/README.md` lists every value.

2. **Linker script.** Put the ETH descriptors and the library's buffers in
   non-cacheable RAM. On the F767 that is SRAM2; see
   `examples/nucleo_f767zi/linker_eth_ram.ld`. The library's section name is
   `.eth_buffers` (configurable).

3. **Add the library to the project.**
   - Clone this repo next to your project, or as a submodule.
   - Include paths: `soem_stm32/port` and `soem_stm32/soem`.
   - Source folders: `soem_stm32/port` and `soem_stm32/soem`.
   - In STM32CubeIDE: Project Properties, C/C++ General, Paths and Symbols,
     then *Source Location*, *Link Folder...*, tick *Link to folder in the
     file system*, and point it at the repo. Do not put the library under
     `Middlewares/`; CubeMX deletes that folder when it regenerates code.

4. **Configure.** Copy `port/soem_stm32_conf_template.h` to your project as
   `soem_stm32_conf.h` (for example `Core/Inc`) and set the handle names,
   PHY address and log macro.

5. **Use it.**

```c
#include "ethercat.h"
#include "ecat_master.h"

HAL_TIM_Base_Start(&htim2);          /* 1 MHz time base */

if (ecat_master_init())              /* link, scan, map, SAFE-OP, OP */
{
    for (;;)                          /* run at a fixed rate, 1 kHz typical */
    {
        wait_for_cycle_tick();
        ecat_master_step();           /* send outputs, receive inputs */

        uint32_t n;
        uint8_t *out = ecat_master_outputs(1, &n);   /* slave 1 process outputs */
        const uint8_t *in = ecat_master_inputs(1, &n);
    }
}
```

`ecat_master_get_status()` returns slave count, expected and last working
counter, cycle and error counters. If the working counter drops, call
`ecat_master_recover()` from your background loop; it re-enables lost or
faulted slaves using SOEM's standard recovery sequence.

## Requirements and limits

- **Non-cacheable DMA memory.** On Cortex-M7 the ETH descriptors and the
  buffers in `SOEM_STM32_DMA_SECTION` must not be cached. The HAL does no
  cache maintenance. The MPU-region approach in the example is the simplest.
- **Timer.** `SOEM_STM32_US_TIMER` must be 32-bit, count up at exactly
  1 MHz, and be started before `ec_init()`. 16-bit timers will not work.
- **Single context.** Call SOEM from one context only (main loop or one
  task). The port has no mutexes. Do not call it from the cycle interrupt;
  set a flag and run the step from the loop, as the example does.
- **Single port.** No cable redundancy (`ec_init_redundant` is not supported).
- **Polled receive.** Receive uses `HAL_ETH_ReadData` in a loop with SOEM's
  timeouts; the ETH interrupt is not needed.
- **HAL version.** Needs the HAL ETH driver with `HAL_ETH_ReadData` and
  `HAL_ETH_RxAllocateCallback` (STM32CubeF7 1.17 or later, CubeH7 1.10 or
  later). If lwIP is also present in the project, its `ethernetif.c` defines
  the same RX callbacks; define `SOEM_STM32_NO_HAL_RX_CALLBACKS` and share one
  pool.
- **Cycle time.** With one or two slaves at 1 kHz on the F767 the step takes
  well under 200 µs. Measure on your hardware before going faster.

## Testing

1. Board to PC only, Wireshark filter `ecat || eth.type == 0x88a4`. The log
   says `no slaves answered (SOEM rc -1)` and Wireshark shows EtherCAT
   broadcast frames. This proves descriptors, DMA and transmit.
2. Connect any slave. The log lists it with vendor and product id and reports
   `all slaves OPERATIONAL`. The working counter must equal the expected value
   every cycle and the error counter stay at zero.
3. Toggle an output as in the example and watch the slave's LED.
4. Pull the cable and reconnect. The error counter climbs, `ecat_master_recover()`
   brings the slave back, no hard fault.

## Troubleshooting

| Symptom | Cause |
|---|---|
| `link timeout` | cable, PHY address, RMII clock not running |
| link up but nothing in Wireshark | descriptors or buffers are cached: check the MPU region covers them (`SubRegionDisable` 0x0) and the linker map |
| `no slaves answered` with a slave connected | RX path: promiscuous filter, buffers cached, or slave not powered |
| frames sent but `ec_config_init` returns 0 | slave answers but working counter is 0: wrong cabling order (IN port) |
| timeouts behave strangely after ~71 minutes | timer is not 32-bit or not 1 MHz |

## License

- `port/` and `examples/`: MIT, see `LICENSE`.
- `soem/`: GNU GPL v2 with the SOEM linking exception, see `LICENSE-SOEM`.
  The exception lets you link SOEM into your own firmware without the GPL
  covering your code, but you must keep the SOEM sources and notices
  available. Keep both license files when you redistribute.
