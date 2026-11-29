/* QEMU virt only. Explicit simulation RAM, not S5L8443 geometry. */
ENTRY(_start)
MEMORY { RAM (rwx) : ORIGIN = 0x40010000, LENGTH = 4M }
SECTIONS {
  .text : { KEEP(*(.text.start)) *(.text*) *(.rodata*) } > RAM
  .data : { *(.data*) } > RAM
  .bss (NOLOAD) : { . = ALIGN(8); __bss_start = .; *(.bss*) *(COMMON); . = ALIGN(8); __bss_end = .; } > RAM
  .stack (NOLOAD) : { . = ALIGN(8); . += 131072; __stack_top = .; } > RAM
  /DISCARD/ : { *(.comment) *(.note*) *(.ARM.exidx*) *(.ARM.extab*) }
}
