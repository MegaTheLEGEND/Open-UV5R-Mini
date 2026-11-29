/* made by tools/mkapi.py from modules.def: do not edit: the whole app slot: core, system, modules (map.h). The rest of the slot stays 0xFF. */
SECTIONS {
  .core 0x01E00100 : { *core*.bin(.data) }
  .system 0x01E06000 : { *system*.bin(.data) }
  .m_weather 0x01E39000 : { *mod/weather.bin(.data) }
  .m_heard 0x01E39800 : { *mod/heard.bin(.data) }
  .m_spectrum 0x01E3A000 : { *mod/spectrum.bin(.data) }
  .m_meter 0x01E3A800 : { *mod/meter.bin(.data) }
  .m_chbook 0x01E3B000 : { *mod/chbook.bin(.data) }
  .m_breakout 0x01E3B800 : { *mod/breakout.bin(.data) }
  .m_cwbeacon 0x01E3C000 : { *mod/cwbeacon.bin(.data) }
  .m_snake 0x01E3C800 : { *mod/snake.bin(.data) }
  .m_btbeacon 0x01E3D000 : { *mod/btbeacon.bin(.data) }
  .m_btserial 0x01E3D800 : { *mod/btserial.bin(.data) }
  .m_btchirp 0x01E3E000 : { *mod/btchirp.bin(.data) }
  .m_btinfo 0x01E3E800 : { *mod/btinfo.bin(.data) }
  .m_sysinfo 0x01E3F000 : { *mod/sysinfo.bin(.data) }
  .m_waterfall 0x01E3F800 : { *mod/waterfall.bin(.data) }
  .m_freqlist 0x01E40000 : { *mod/freqlist.bin(.data) }
  .m_marine 0x01E40800 : { *mod/marine.bin(.data) }
  .m_antenna 0x01E41000 : { *mod/antenna.bin(.data) }
  .m_timer 0x01E41800 : { *mod/timer.bin(.data) }
  .m_hamref 0x01E42000 : { *mod/hamref.bin(.data) }
  .m_dodge 0x01E42800 : { *mod/dodge.bin(.data) }
  .m_reflex 0x01E43000 : { *mod/reflex.bin(.data) }
  .m_textaes 0x01E44000 : { *mod/textaes.bin(.data) }
  .m_text 0x01E46000 : { *mod/text.bin(.data) }
  .m_findhub 0x01E48000 : { *mod/findhub.bin(.data) }
  .m_btscan 0x01E49000 : { *mod/btscan.bin(.data) }
  .m_fcopy 0x01E4B000 : { *mod/fcopy.bin(.data) }
  .m_morseapp 0x01E4C000 : { *mod/morseapp.bin(.data) }
  .m_subghz 0x01E4D000 : { *mod/subghz.bin(.data) }
  .m_aprs 0x01E4F000 : { *mod/aprs.bin(.data) }
  ASSERT(SIZEOF(.core) <= 0x5F00, "the core is too big")
  ASSERT(SIZEOF(.system) <= 0x33000, "the system is too big: leave something out (features.mk)")
}
