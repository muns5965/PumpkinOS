SECTIONS {
  . = 0;
  /* calls and constants are reached PC-relative (+-32 KB), so what both halves
     use (traps, strings) sits between them; ld reports any reference too far */
  .text : { *(.text.start) *(.text.near) *runtime.o(.text*) *glue.o(.text*) *(.rodata*) *(.text*) }
  .data : { *(.data*) *(.bss*) *(COMMON) }
  ASSERT(SIZEOF(.data) == 0, "globals are not possible here")
  ASSERT(SIZEOF(.text) < 65536, "runtime does not fit one code resource")
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame) }
}
