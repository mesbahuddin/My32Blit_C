ENTRY(_sbrk)
MEMORY {
  FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 64K
  RAM (rw) : ORIGIN = 0x20000000, LENGTH = 128K
}
__heap_start = 0x24001000;
__heap_end = 0x24002000;
SECTIONS {
  .text : { *(.text*) *(.rodata*) } >FLASH
  .data : { *(.data*) } >RAM AT>FLASH
  .bss (NOLOAD) : { *(.bss*) *(COMMON) } >RAM
  /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) }
}
