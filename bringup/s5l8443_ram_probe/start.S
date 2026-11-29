/*
 * Clean-room MIT bare-metal ARMv6 startup for S5L8443 RAM telemetry probe.
 * RAM-ONLY: never flashes NAND, never touches unverified MMIO registers.
 */
    .syntax unified
    .arm

    .section .text.start, "ax", %progbits
    .global _start
    .type _start, %function

_start:
#ifdef PROBE_MODE_BOOT
    ldr     sp, =__probe_stack_top
#else
    /* Callable entry: preserve caller stack/registers for pwnDFU call */
    push    {r4-r11, lr}
#endif

    /* Zero .bss */
    ldr     r0, =__bss_start
    ldr     r1, =__bss_end
    mov     r2, #0
1:
    cmp     r0, r1
    strlo   r2, [r0], #4
    blo     1b

    /* Invoke C telemetry probe; returns CP15 MIDR in r0 */
    bl      probe_main

#ifdef PROBE_MODE_BOOT
    /* Park safely in low-power WFI loop (ARMv6 CP15 wait-for-interrupt) */
    mov     r1, #0
2:
    mcr     p15, 0, r1, c7, c0, 4
    b       2b
#else
    pop     {r4-r11, pc}
#endif
    .size _start, . - _start
