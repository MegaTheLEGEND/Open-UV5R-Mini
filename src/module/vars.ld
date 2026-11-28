/* made by tools/mkapi.py from modules.def: do not edit: the variables modules use, at the start of .data (src/firmware.ld) */
. = __data_start + 0x0; KEEP(*(.data.gAppTickMs .bss.gAppTickMs .sdata.gAppTickMs .sbss.gAppTickMs))
. = __data_start + 0x4; KEEP(*(.data.gAppsUptimeMs .bss.gAppsUptimeMs .sdata.gAppsUptimeMs .sbss.gAppsUptimeMs))
. = __data_start + 0x8; KEEP(*(.data.gAppsTune .bss.gAppsTune .sdata.gAppsTune .sbss.gAppsTune))
. = __data_start + 0xC; KEEP(*(.data.gAppsChannel .bss.gAppsChannel .sdata.gAppsChannel .sbss.gAppsChannel))
. = __data_start + 0x10; KEEP(*(.data.gAppsFlashOk .bss.gAppsFlashOk .sdata.gAppsFlashOk .sbss.gAppsFlashOk))
. = __data_start + 0x14; KEEP(*(.data.gVfo .bss.gVfo .sdata.gVfo .sbss.gVfo))
. = __data_start + 0x54; KEEP(*(.data.gMonBt .bss.gMonBt .sdata.gMonBt .sbss.gMonBt))
. = __data_start + 0x58; KEEP(*(.data.gMorseSource .bss.gMorseSource .sdata.gMorseSource .sbss.gMorseSource))
. = __data_start + 0x5C; KEEP(*(.data.gMorseToneLevel .bss.gMorseToneLevel .sdata.gMorseToneLevel .sbss.gMorseToneLevel))
. = __data_start + 0x60; KEEP(*(.data.gBtLe .bss.gBtLe .sdata.gBtLe .sbss.gBtLe))
. = __data_start + 0x120; KEEP(*(.data.gMonApp .bss.gMonApp .sdata.gMonApp .sbss.gMonApp))
. = __data_start + 0x124; KEEP(*(.data.gTextActive .bss.gTextActive .sdata.gTextActive .sbss.gTextActive))
. = __data_start + 0x200;
