OUTPUT_FORMAT(binary)
SECTIONS {
  . = 0;
  .driver : { *(.header) *(.text*) *(.rodata*) *(.data*) }
  .bss : { *(.bss*) *(COMMON) }
  stacktop = ALIGN(16) + 4096;
  ASSERT(stacktop < 0xff00, "driver exceeds one segment")
  /DISCARD/ : { *(.note*) *(.comment*) *(.eh_frame*) }
}
