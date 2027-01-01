/* Open-UV5R-Mini: Simplified Chinese 12 x 12 glyphs, embedded in the firmware image.
 *
 * The Han subset the zh strings need lives in the system image (ui/cjk_table.c, generated from Fusion
 * Pixel 12px): sorted u16 code points and 18-byte glyphs. Nothing is read from or written to the
 * external flash, so the apps area (EXTFLASH_APPS_LO 0x100000) stays where it is.
 *
 * Each glyph is 18 bytes: bit i of byte i >> 3 is pixel (row = i / 12, column = i % 12). */
#ifndef UI_EXTFONT_H
#define UI_EXTFONT_H

#include <stdbool.h>
#include <stdint.h>

#define EXTFONT_GLYPH_BYTES 18

/* Always true: the table is part of the image. */
bool EXTFONT_Init(void);
bool EXTFONT_Ok(void);
int  EXTFONT_Count(void);
/* Codepoint -> glyph index, -1 when this image's subset has no such character. */
int  EXTFONT_Lookup(uint32_t cp);
/* Glyph index -> EXTFONT_GLYPH_BYTES bytes in out. false = out of range. */
bool EXTFONT_Glyph(int idx, uint8_t *out);
/* 0: ok (the embedded table has no header to refuse). */
uint8_t EXTFONT_State(void);

#endif
