/* QEMU virt board only. Not an S5L8443 memory map. */
ENTRY(_start)
MEMORY { RAM (rwx) : ORIGIN = 0x40010000, LENGTH = 256K }
SECTIONS {
  .text : { KEEP(*(.text.start)) *(.text*) *(.rodata*) } > RAM
  .data : { *(.data*) } > RAM
  .bss (NOLOAD) : { . = ALIGN(4); __bss_start = .; *(.bss*) *(COMMON); . = ALIGN(4); __bss_end = .; } > RAM
  .stack (NOLOAD) : { . = ALIGN(8); . += 32768; __stack_top = .; } > RAM
  /DISCARD/ : { *(.comment) *(.note*) *(.ARM.exidx*) *(.ARM.extab*) }
}
