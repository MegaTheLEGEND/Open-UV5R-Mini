/* Open-UV5R-Mini: the Simplified Chinese 12 x 12 glyphs, a pack on the external flash (docs/CHINESE.md).
 *
 * The zh strings need 2515 Han characters (tools/zh_glyphs.json). They are not in the system image: the image has
 * only 62 KB free at most and the face took 45 KB of it. The pack is an app of the shelf (module/shelf.h), hidden
 * from the menu, installed from the web page (web/fonts/zh.bin, tools/gen_cjkfont.py): an image of at most
 * MAP_BIG_LEN bytes whose ModHead_t and AppDef_t make the shelf take it, with the glyph table behind them.
 *
 * The pack itself (all little-endian, offsets from the start of the image):
 *   0x68  PackHead_t: magic "ZHF1", version, count, block (32), index_off, table_off, glyphs_off
 *   index 4 bytes a block: u16 first code point, u16 offset of the block from table_off
 *   table a block: u16 first code point, then count-1 steps (1 byte; 0xFF then u16 for a step over 254)
 *   glyphs count x 18 bytes: bit i of byte i >> 3 is pixel (row = i / 12, column = i % 12)
 *
 * Without the pack (or with one this build cannot read) EXTFONT_Ok() is false: the zh build shows its English
 * strings (src/lang/zh_rt.h) and nothing draws Han. EXTFONT_SHELF_ID is the shelf id the pack keeps: 63, outside
 * the ids of the menu apps (module/modules.def). */
#ifndef UI_EXTFONT_H
#define UI_EXTFONT_H

#include <stdbool.h>
#include <stdint.h>

#define EXTFONT_GLYPH_BYTES 18
#define EXTFONT_SHELF_ID    63u
#define EXTFONT_SHELF_NAME  "ZH FONT"

/* Finds and checks the pack on the shelf: call after SHELF_Init(). false: no usable pack. */
bool EXTFONT_Init(void);
/* True once EXTFONT_Init() found a good pack; the zh strings use it to pick Chinese or English. */
bool EXTFONT_Ok(void);
int  EXTFONT_Count(void);
/* Codepoint -> glyph index, -1 when the pack has no such character. */
int  EXTFONT_Lookup(uint32_t cp);
/* Glyph index -> EXTFONT_GLYPH_BYTES bytes in out. false = out of range or no pack. */
bool EXTFONT_Glyph(int idx, uint8_t *out);
/* 0: ok, 1: no pack on the shelf, 2: a pack this build cannot read. */
uint8_t EXTFONT_State(void);

#endif
