ENTRY(installer_test_install)
MEMORY {
 FLASH (rx) : ORIGIN = 0x08000000, LENGTH = 64K
 RAM (rw) : ORIGIN = 0x24000000, LENGTH = 512K
}
SECTIONS {
 .text : { *(.text*) *(.rodata*) } >FLASH
 .data : { *(.data*) } >RAM AT>FLASH
 .bss (NOLOAD) : { *(.bss*) *(COMMON) } >RAM
 /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) }
}
