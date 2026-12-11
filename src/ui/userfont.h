/* Open-UV5R-Mini: a channel name in an installed bitmap font (ui/userfont.c).
 *
 * Two font slots of 2048 bytes lie in one 4 KB sector of the external flash, 0xC8000 (EXTFLASH_FONT_LO/HI): slot 1 at
 * 0xC8000, slot 2 at 0xC8800. A slot is a 32-byte header and then its glyphs:
 *
 *   +0   'F' 'N' 'T' '1'        magic
 *   +4   width 1..15            a glyph's columns
 *   +5   height 1..14           its rows (the big line of the main screen is 14)
 *   +6   first character        uint16, little endian: 0x20
 *   +8   count                  uint16, little endian: 64 (0x20..0x5F, as the built-in font)
 *   +10  bytes per column       ceil(height / 8): 1 or 2
 *   +11  three zero bytes
 *   +14  name 16 bytes          ASCII 0x20..0x7E, zero padded
 *   +30  CRC16/XMODEM           of the 30 bytes before it and all the glyphs, little endian
 *
 * The glyphs follow, 64 one after the other, each width columns of bpc bytes. Bit 0 of the first byte of a column is
 * the top row, bit 7 is row 8, bit 0 of the second byte is row 9: the built-in gFont5x7's orientation. width * bpc *
 * 64 + 32 is at most 1952 of the 2048 bytes. A slot whose magic, size, CRC or name is wrong has no font.
 *
 * Only lowercase is different from the built-in font: it is drawn as uppercase, and a character outside 0x20..0x5F
 * is '?'. A glyph's width is its whole cell, with no column of background between glyphs.
 */
#ifndef UI_USERFONT_H
#define UI_USERFONT_H

#include <stdbool.h>
#include <stdint.h>

#define UFONT_SLOTS     2u
#define UFONT_SLOT_SIZE 2048u
#define UFONT_HEADER    32u
#define UFONT_FIRST     0x20
#define UFONT_COUNT     64
#define UFONT_NAME_LEN  16

/* A slot's font: its name (zero terminated, 17 bytes), width and height. False for an empty slot, an empty name,
 * and a slot number other than 1 and 2. */
bool    UFONT_SlotInfo(unsigned slot, char name[17], uint8_t *w, uint8_t *h);

/* At power-on, after THEME_Init: the active slot's header, kept in a static (the header only; the glyphs are read
 * from the flash as they are drawn). */
void    UFONT_Init(void);
/* The active slot's header again, after it changed in the flash (THEME_FontSet, the remote link's font upload). */
bool    UFONT_Reload(void);

bool    UFONT_Ready(void);              /* the active slot has a font */
uint8_t UFONT_Width(void);              /* one glyph's columns, 0 when there is no font */
uint8_t UFONT_Height(void);             /* its rows */

/* Draws the string at (x, y) and returns the x after it. At most max_chars characters, and nothing that would go
 * past the LCD. MON_Char sees the characters, as with UI_PrintString. */
uint8_t UFONT_Print(const char *s, uint8_t x, uint8_t y, uint16_t fg, uint16_t bg, uint8_t max_chars);

#endif
