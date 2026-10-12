/*
 * Startup code for standalone 32Blit .blit applications.
 * Based on the reference SDK's startup_user.S.
 *
 * The game header at offset 0 contains:
 *   - magic "BLIT"
 *   - address of render function pointer (firmware reads through this)
 *   - address of tick function pointer (firmware reads through this)
 *   - do_init entry point
 *   - _flash_end
 *   - device_id, API version
 */

    .syntax unified
    .cpu cortex-m7
    .fpu softvfp
    .thumb

    .extern render
    .extern tick_wrapper
    .extern c_do_init
    .type  c_do_init, %function

    .section .text.do_init
    .globl do_init
    .type  do_init, %function
do_init:
    push {r4, lr}
    mov  r4, r0

    /* Copy the data segment initializers from flash to SRAM */
    movs r1, #0
    b    LoopCopyDataInit

CopyDataInit:
    ldr  r3, =_sidata
    add r3, r4
    ldr  r3, [r3, r1]
    str  r3, [r0, r1]
    adds r1, r1, #4

LoopCopyDataInit:
    ldr  r0, =_sdata
    ldr  r3, =_edata
    adds r2, r0, r1
    cmp  r2, r3
    bcc  CopyDataInit

    /* Zero fill the bss segment */
    ldr  r2, =_sbss
    b    LoopFillZerobss

FillZerobss:
    movs r3, #0
    str  r3, [r2], #4

LoopFillZerobss:
    ldr  r3, = _ebss
    cmp  r2, r3
    bcc  FillZerobss

    /* Custom initialized sections have their own FLASH load addresses.
     * Add the installed image offset exactly once, as for .data above. */
    ldr r0, =_sidtcm_data
    add r0, r4
    ldr r1, =_dtcm_start
    ldr r2, =_dtcm_end
    bl CopyCustomWords
    ldr r0, =_siram_d2
    add r0, r4
    ldr r1, =_ram_d2_start
    ldr r2, =_ram_d2_end
    bl CopyCustomWords

    ldr r0, =_sdtcm_bss
    ldr r1, =_edtcm_bss
    bl ZeroCustomWords
    ldr r0, =_sram_d2_bss
    ldr r1, =_eram_d2_bss
    bl ZeroCustomWords

    /* Copy ITCM code from FLASH LMA to ITCM VMA */
    ldr  r0, =_siitcm_text
    add  r0, r4
    ldr  r1, =_sitcm_text
    ldr  r2, =_eitcm_text
    cmp  r1, r2
    bhs  ItcmDone

ItcmLoop:
    ldr  r3, [r0], #4
    str  r3, [r1], #4
    cmp  r1, r2
    blo  ItcmLoop

ItcmDone:
    dsb
    isb

    /* Call static constructors (C++ only — safe no-op in C builds) */
    bl   __libc_init_array

    /* Call the application's C init bridge */
    bl   c_do_init

    pop  {r4, pc}

CopyCustomWords:
    cmp r1, r2
    bhs CopyCustomDone
    ldr r3, [r0], #4
    str r3, [r1], #4
    b CopyCustomWords
CopyCustomDone:
    bx lr

ZeroCustomWords:
    movs r3, #0
ZeroCustomLoop:
    cmp r0, r1
    bhs ZeroCustomDone
    str r3, [r0], #4
    b ZeroCustomLoop
ZeroCustomDone:
    bx lr

    /*
     * Game header — must be at the very start of the binary (offset 0).
     * The firmware reads this to find init/render/tick.
     *
     * render and tick fields store the ADDRESSES of function pointer
     * variables, not direct function pointers. The firmware reads
     * through these to get the actual functions to call.
     */
    .section .game_header,"a",%progbits
    .global g_pfnVectors

g_pfnVectors:
    .word  0x54494C42          /* magic: "BLIT" */
    .word  render              /* render function */
    .word  tick_wrapper        /* tick function */
    .word  do_init             /* init entry point */
    .word  _flash_end          /* end of flash usage */
    .word  0x00000001          /* device_id=1 (STM32H7_32BLIT) + 3 bytes padding */
    .hword 1                   /* api_version_major */
    .hword 0                   /* api_version_minor */
