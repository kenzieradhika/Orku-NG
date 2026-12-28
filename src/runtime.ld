SECTIONS {
  . = 0;
  .runtime : { KEEP(*(.table)) *(.text*) *(.rodata*) }
  /DISCARD/ : { *(.eh_frame*) *(.comment*) *(.note*) }
  .unexpected : { *(.data*) *(.bss*) *(.got*) }
  ASSERT(SIZEOF(.unexpected) == 0, "runtime must be position independent and immutable")
}
