/* Add to STM32F767ZITX_FLASH.ld.
 * SRAM2 (16 KB at 0x2007C000) is reserved for Ethernet DMA memory and made
 * non-cacheable by MPU region 0. RAM shrinks from 512K to 496K so the stack
 * never grows into it. */

MEMORY
{
  RAM    (xrw) : ORIGIN = 0x20000000, LENGTH = 496K
  SRAM2  (xrw) : ORIGIN = 0x2007C000, LENGTH = 16K
  FLASH  (rx)  : ORIGIN = 0x08000000, LENGTH = 2048K
}

SECTIONS
{
  .eth_ram (NOLOAD) :
  {
    . = ALIGN(4);
    *(.RxDecripSection)   /* CubeMX eth.c: RX DMA descriptors */
    *(.TxDecripSection)   /* CubeMX eth.c: TX DMA descriptors */
    *(.eth_buffers)       /* soem_stm32: TX bounce buffer + RX pool */
    . = ALIGN(4);
  } >SRAM2

  /* ... rest of the CubeIDE generated script unchanged ... */
}
