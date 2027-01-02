/* Fusion Pixel 12px: the 6 x 12 half-width face (0x20..0x7E, 12 bytes each) of the zh build.
 *
 * The 12 x 12 Han glyphs come from the pack on the external flash (ui/extfont.h). A Han glyph is 18 bytes:
 * 12 x 12 bits, row-major, bit i of byte i >> 3 is (row = i / 12, column = i % 12). */
#ifndef UI_CJKFONT_H
#define UI_CJKFONT_H
#include <stdint.h>

#define CJK_W 12
#define CJK_H 12
#define CJK_BPC 2
#define CJK_GLYPH_BYTES 18	/* 12 x 12 bits, packed row by row */

#define ASCII12_W 6
#define ASCII12_H 12
#define ASCII12_FIRST 0x20
#define ASCII12_COUNT 95
#define ASCII12_GLYPH_BYTES (ASCII12_W * 2)

/* The twelve pixels of glyph row 0..11, bit 0 = leftmost pixel. */
static inline uint16_t CJK_RowBits(const uint8_t *g, unsigned row)
{
	unsigned bit = row * CJK_W;
	const uint8_t *p = g + (bit >> 3);
	unsigned v = (unsigned)p[0] | ((unsigned)p[1] << 8);

	return (uint16_t)((v >> (bit & 7)) & ((1u << CJK_W) - 1u));
}

/* 0x20..0x7E -> 点阵首字节(每字 ASCII12_GLYPH_BYTES); 其余返回 '?'。
 * 汉字走 ui/extfont.h: EXTFONT_Lookup() 取序号, EXTFONT_Glyph() 把 18 字节读进调用者的缓冲。 */
const uint8_t *ASCII12_Glyph(unsigned char c);

#endif
