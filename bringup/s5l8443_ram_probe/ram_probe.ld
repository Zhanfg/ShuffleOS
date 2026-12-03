/*
 * RAM-ONLY S5L8443 Telemetry Probe Linker Script.
 * NOT FOR NAND FLASHING.
 *
 * Links at 0x22000000 (the SRAM image load base observed in upstream DFU boot).
 * Reserves deterministic telemetry slot at 0x22000400 and keeps total image
 * strictly compact within the first 2 KB of SRAM.
 */
ENTRY(_start)

MEMORY
{
    SRAM_PROBE (rwx) : ORIGIN = 0x22000000, LENGTH = 4K
}

SECTIONS
{
    .text 0x22000000 : {
        KEEP(*(.text.start))
        *(.text*)
        *(.rodata*)
    } > SRAM_PROBE

    .data : ALIGN(4) {
        *(.data*)
    } > SRAM_PROBE

    .bss (NOLOAD) : ALIGN(4) {
        __bss_start = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        __bss_end = .;
    } > SRAM_PROBE

    ASSERT(. <= 0x22000400, "Code/BSS must fit before fixed telemetry slot 0x22000400")

    __telemetry_addr = 0x22000400;
    __probe_stack_top = 0x22001000;

    /DISCARD/ : {
        *(.comment)
        *(.note*)
        *(.ARM.exidx*)
        *(.ARM.extab*)
    }
}
