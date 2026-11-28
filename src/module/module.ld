/* Open-UV5R-Mini: one app module (docs/PATCH-UPDATE.md). Linked on its own, at its own place, against the system's
 * fixed entries (api.ld): nothing of the system's layout is in it. APP_* come from modules.mk. */
INCLUDE src/module/api.ld
ENTRY(APP_DEF)
MEMORY {
  slot (rx)  : ORIGIN = 0x01E39000, LENGTH = 0x19000
  ram (rwx)  : ORIGIN = 0x0002A900, LENGTH = 0x14C0
}
SECTIONS {
  .head APP_AT : {
    LONG(0x31444F4D) SHORT(API_MAJOR) SHORT(API_COUNT) LONG(APP_DEF) LONG(__mod_end - APP_AT)
    LONG(__data_load) LONG(__data_start) LONG(__data_end) LONG(__bss_end)
    BYTE(APP_ID) BYTE(APP_FLAGS) BYTE(APP_SECTORS) BYTE(0) LONG(1)
    LONG(0) LONG(0) LONG(0) LONG(0) LONG(0) LONG(0)
  } > slot
  .text : { KEEP(*(.rodata.APP_*)) *(.text*) *(.rodata*) *(.srodata*) . = ALIGN(4); } > slot
  .data APP_RAM : ALIGN(4) { __data_start = .; *(.data*) *(.sdata*) . = ALIGN(4); __data_end = .; } > ram AT> slot
  __data_load = LOADADDR(.data);
  __mod_end = __data_load + SIZEOF(.data);
  .bss (NOLOAD) : ALIGN(4) { *(.bss*) *(.sbss*) *(.ram2*) *(COMMON) . = ALIGN(4); __bss_end = .; } > ram
  ASSERT(__mod_end <= APP_AT + APP_SECTORS * 0x1000, "the module is bigger than its sectors (modules.def)")
  ASSERT(__bss_end <= APP_RAM + APP_RAM_LEN, "the module uses more RAM than it has (modules.def)")
  /DISCARD/ : { *(.comment) *(.note*) *(.llvm*) *(.eh_frame*) }
}
