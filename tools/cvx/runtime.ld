SECTIONS {
  . = 0;
  /* calls and constants are reached PC-relative (+-32 KB), so what both halves
     use (traps, strings) sits between them, with the one very large
     function (.far) after that so the rest of the runtime stays in reach;
     ld reports any reference too far */
  .text : { *(.text.start) *(.text.near) *runtime.o(.text*) *runtime.o(.rodata.str*) *(.mid*) *glue.o(.text*) *(.far*) *(EXCLUDE_FILE(*cvdb.o) .rodata*) *cvdb.o(.rodata*) *(.text*) *(.tail*) }
  .data : { *(.data*) *(.bss*) *(COMMON) }
  ASSERT(SIZEOF(.data) == 0, "globals are not possible here")
  ASSERT(SIZEOF(.text) < 65536, "runtime does not fit one code resource")
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame) }
}
