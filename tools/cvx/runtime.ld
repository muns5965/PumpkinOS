SECTIONS {
  . = 0;
  .text : { *(.text.start) *(.text*) *(.rodata*) }
  .data : { *(.data*) *(.bss*) *(COMMON) }
  ASSERT(SIZEOF(.data) == 0, "globals are not possible here")
  ASSERT(SIZEOF(.text) < 32768, "too large for PC relative code")
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame) }
}
