/*
 * Linker script for 32Blit C Applications
 * VERSION 4 — Reference-aligned memory layout
 *
 * Changes from V3:
 *   - Framebuffer moved to D2 SRAM at 0x3000FC00 (225 KB) to match C++ reference SDK
 *   - AXI SRAM partitioned:
 *       - AXI_RAM_DATA: 0x24000000 (362 KB) for data, BSS, stack, heap
 *       - AXI_RAM_LTDC: 0x2405A800 (150 KB) for LTDC front-buffer
 *   - DTCMRAM kept at 0x2000A000 (64 KB) for HOT_DATA
 *   - RAM_D2_FREE: 0x30000000 (63 KB) for free D2 RAM buffers (like .ram_d2 data_mem)
 */

ENTRY(do_init)

_Min_Heap_Size = 0x4000;  /* 16KB */
_Min_Stack_Size = 0x2000; /* 8KB */

MEMORY
{
  ITCMRAM (xrw)       : ORIGIN = 0x00000000, LENGTH = 62K
  DTCMRAM (xrw)       : ORIGIN = 0x2000A000, LENGTH = 64K
  AXI_RAM_DATA (xrw)  : ORIGIN = 0x24000000, LENGTH = 362K
  AXI_RAM_LTDC (rw)   : ORIGIN = 0x2405A800, LENGTH = 150K
  AXI_RAM_FB (rw)     : ORIGIN = 0x3000FC00, LENGTH = 225K
  RAM_D2 (xrw)        : ORIGIN = 0x30000000, LENGTH = 63K
  FLASH (rx)          : ORIGIN = 0x90000000, LENGTH = 32768K
  API (rw)            : ORIGIN = 0x0000f800, LENGTH = 2K
}

SECTIONS
{
  /* The game header MUST be at offset 0 of the binary.
   * startup_user.S places g_pfnVectors in .game_header section. */
  .text :
  {
    . = ALIGN(4);
    KEEP(*(.game_header))
    *(.text)
    *(.text*)

    /* init/fini arrays for __libc_init_array */
    . = ALIGN(4);
    __preinit_array_start = .;
    KEEP (*(.preinit_array))
    __preinit_array_end = .;

    . = ALIGN(4);
    __init_array_start = .;
    KEEP (*(SORT(.init_array.*)))
    KEEP (*(.init_array))
    __init_array_end = .;

    . = ALIGN(4);
    __fini_array_start = .;
    KEEP (*(SORT(.fini_array.*)))
    KEEP (*(.fini_array))
    __fini_array_end = .;

    KEEP (*(.init))
    KEEP (*(.fini))

    . = ALIGN(4);
    _etext = .;
  } >FLASH

  .got :
  {
    . = ALIGN(4);
    _gotstart = .;
    *(.got*)
    _gotend = .;
  } > FLASH

  .rodata :
  {
    . = ALIGN(4);
    *(.rodata)
    *(.rodata*)
    . = ALIGN(4);
    _etext_rodata = .;
  } >FLASH

  .ARM.extab   : { *(.ARM.extab* .gnu.linkonce.armextab.*) } >FLASH
  .ARM : {
    __exidx_start = .;
    *(.ARM.exidx*)
    __exidx_end = .;
  } >FLASH

  .itcm : ALIGN(4)
  {
    *(.itcm)
    *(.itcm*)
  } >FLASH

  _sitcm_text = .;
  _eitcm_text = .;
  _siitcm_text = .;

  _sidata = LOADADDR(.data);

  .data :
  {
    . = ALIGN(4);
    _sdata = .;
    *(.data)
    *(.data*)
    . = ALIGN(4);
    _edata = .;
  } >AXI_RAM_DATA AT> FLASH

  _flash_end = LOADADDR(.data) + SIZEOF(.data);

  .bss :
  {
    . = ALIGN(4);
    _sbss = .;
    __bss_start__ = _sbss;
    *(.bss)
    *(.bss*)
    *(COMMON)
    . = ALIGN(4);
    _ebss = .;
    __bss_end__ = _ebss;
  } >AXI_RAM_DATA

  ._user_heap_stack :
  {
    . = ALIGN(8);
    PROVIDE ( end = . );
    PROVIDE ( _end = . );
    . = . + _Min_Heap_Size;
    . = . + _Min_Stack_Size;
    . = ALIGN(8);
  } >AXI_RAM_DATA

  /* HOT_DATA section: frequently accessed lookup tables in 1-cycle DTCM.
   * Annotate with __attribute__((section(".dtcm_data"))) or HOT_DATA macro. */
  .dtcm_data (NOLOAD):
  {
    . = ALIGN(4);
    _dtcm_start = .;
    *(.dtcm_data)
    *(.dtcm_data*)
    . = ALIGN(4);
    _dtcm_end = .;
  } >DTCMRAM

  /* Free D2 RAM region for large buffers */
  .ram_d2 (NOLOAD):
  {
    . = ALIGN(4);
    _ram_d2_start = .;
    *(.ram_d2)
    *(.ram_d2*)
    . = ALIGN(4);
    _ram_d2_end = .;
  } >RAM_D2

  /* Map the game's framebuffer to the engine's physical BACK BUFFER address */
  .fb (NOLOAD):
  {
    . = ALIGN(4);
    __fb_start = .;
    . = . + (320 * 240 * 1);
    __fb_end = .;
  } >AXI_RAM_FB

  /* LTDC framebuffer region */
  .ltdc (NOLOAD):
  {
    . = ALIGN(4);
    __ltdc_start = .;
    KEEP(*(.ltdc))
    __ltdc_end = .;
  } >AXI_RAM_LTDC

  /* Firmware API table at fixed address 0xF800 (DTCM).
   * The firmware places the API struct here; standalone apps read it. */
  .api (NOLOAD):
  {
    . = ALIGN(4);
    __api_start = .;
    KEEP(*(.api))
    __api_end = .;
  } >API

}
