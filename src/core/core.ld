/* Open-UV5R-Mini: the core's linker script (src/core/core.c, src/module/map.h). RAM is the system's, used before the
 * system starts: RAM code at 0x1000, variables at 0x14000 (as src/firmware.ld). */
ENTRY(_start)
MEMORY {
  flash (rx) : ORIGIN = 0x01E00100, LENGTH = 0x5F00
  ramx (rx)  : ORIGIN = 0x02001000, LENGTH = 0x2000
  ram (rwx)  : ORIGIN = 0x00014000, LENGTH = 0xE000
}
SECTIONS {
  .entry : { KEEP(*(.entry)) } > flash
  .text : { *(.text*) *(.rodata*) *(.srodata*) KEEP(*(.syshead.kind)) . = ALIGN(4); } > flash
  .ramfunc : ALIGN(4) { __ramfunc_start = .; *(.ramfunc*) . = ALIGN(4); __ramfunc_end = .; } > ramx AT> flash
  __ramfunc_load = LOADADDR(.ramfunc);
  .data : ALIGN(4) { __data_start = .; *(.data*) *(.sdata*) . = ALIGN(4); __data_end = .; } > ram AT> flash
  __data_load = LOADADDR(.data);
  .bss (NOLOAD) : ALIGN(4) { __bss_start = .; *(.bss*) *(.sbss*) *(COMMON) . = ALIGN(4); __bss_end = .; } > ram
  /DISCARD/ : { *(.comment) *(.note*) *(.llvm*) *(.eh_frame*) }
}
