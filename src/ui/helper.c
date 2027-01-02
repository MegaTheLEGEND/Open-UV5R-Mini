/* Open-UV5R-Mini: text drawing. */
#include "ui/helper.h"
#include "driver/gpio.h"
#include "driver/st7735s.h"
#include "board.h"
#include "ui/font.h"
#if !CORE_BUILD
#include "ui/userfont.h"          /* the system font: the core image has the built-in one only */
#if UI_LANGUAGE == 9
#include "ui/cjkfont.h"           /* the 6 x 12 half-width face (src/ui/cjkfont.c) */
#include "ui/extfont.h"           /* the Han glyphs, in the image (src/ui/extfont.c) */
#endif
#endif
#include "app/monitor.h"

#if UI_LANGUAGE == 9 && !CORE_BUILD
/* Draw one 10x10 Fusion Han glyph. The advance cell is CJK_W x CJK_H. */
static void draw_cjk(const uint8_t *g, uint8_t x, uint8_t y, uint16_t fg, uint16_t bg, uint8_t scale)
{
	uint8_t cs = scale;                  /* 12 x 12 doubled to 24 x 24, as the half-width cells are */

	ST7735S_SetWindow(x, y, CJK_W * cs, CJK_H * cs);
	for (uint8_t row = 0; row < CJK_H * cs; row++) {
		uint16_t rb = CJK_RowBits(g, (unsigned)(row / cs));

		for (uint8_t col = 0; col < CJK_W * cs; col++) {
			int on = (rb >> (col / cs)) & 1;
			ST7735S_PushPixel(on ? fg : bg);
		}
	}
	ST7735S_End();
}

/* The 6 x 12 half-width glyphs of the same 12 px face: digits, letters and punctuation at the height of
 * the Han characters, so a line is one 12 px band rather than 5x7 letters beside 12 px Han. */
static void draw_ascii12(const uint8_t *g, uint8_t x, uint8_t y, uint16_t fg, uint16_t bg)
{
	ST7735S_SetWindow(x, y, ASCII12_W, ASCII12_H);
	for (uint8_t row = 0; row < ASCII12_H; row++)
		for (uint8_t col = 0; col < ASCII12_W; col++) {
			int on = (g[col * 2 + row / 8] >> (row % 8)) & 1;
			ST7735S_PushPixel(on ? fg : bg);
		}
	ST7735S_End();
}

/* The same cell at a scale: the large frequency and channel name on the main screen. */
static void draw_ascii12s(const uint8_t *g, uint8_t x, uint8_t y, uint16_t fg, uint16_t bg, uint8_t scale)
{
	if (scale <= 1) {
		draw_ascii12(g, x, y, fg, bg);
		return;
	}
	ST7735S_SetWindow(x, y, ASCII12_W * scale, ASCII12_H * scale);
	for (uint8_t row = 0; row < ASCII12_H * scale; row++)
		for (uint8_t col = 0; col < ASCII12_W * scale; col++) {
			uint8_t gc = col / scale, gr = row / scale;
			int on = (g[gc * 2 + gr / 8] >> (gr % 8)) & 1;
			ST7735S_PushPixel(on ? fg : bg);
		}
	ST7735S_End();
}

/* A 3-byte UTF-8 CJK sequence that is in the subset: returns its glyph index and advances *s past it.
 * Returns -1 for anything else (the caller falls back to FONT_Next, which draws '?'). */
static int cjk_next(const char **s)
{
	const unsigned char *p = (const unsigned char *)*s;
	uint32_t cp;
	int idx;

	if (p[0] < 0xE0 || p[0] > 0xEF || (p[1] & 0xC0) != 0x80 || (p[2] & 0xC0) != 0x80)
		return -1;
	cp = ((p[0] & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);
	idx = EXTFONT_Lookup(cp);
	if (idx < 0)
		return -1;
	*s = (const char *)p + 3;
	return idx;
}
#endif

static void draw_char(char c, uint8_t x, uint8_t y, uint16_t fg, uint16_t bg, uint8_t scale)
{
#if CORE_BUILD                            /* the core's own letters: it is never patched, so it stays as it was */
	if (c >= 'a' && c <= 'z')
		c -= 'a' - 'A';
	if (c < FONT_FIRST || c > FONT_LAST)
		c = '?';
	const uint8_t *glyph = gFont5x7[c - FONT_FIRST];
#else
	unsigned char u = (unsigned char)c;   /* folded already (FONT_Next) */
	bool plain = u >= FONT_FIRST && u <= FONT_LAST;
	const uint8_t *glyph = plain ? gFont5x7[u - FONT_FIRST] : gFont5x7Latin[FONT_Index(u) - 64u];
#if UI_LANGUAGE == 9
	bool fusion = u >= ASCII12_FIRST && u < ASCII12_FIRST + ASCII12_COUNT;   /* 0x20..0x7E: the same 12 px face */
#endif
#endif
#if !CORE_BUILD
	uint8_t  sw, sh;
	const uint8_t *sg = plain ? UFONT_SysGlyph(u, &sw, &sh) : 0;   /* a slot used as the system font, if any: no accents in it */
#endif
#if MON_ENABLE                           /* what the screen says, for the PC (!screen) */
#if CORE_BUILD
	MON_Char(c, x, y, scale);
#else
	MON_Char(FONT_Plain(u), x, y, scale);
#endif
#endif

#if !CORE_BUILD
	/* The system font puts its glyph in the top left of the same 6 x 8 cell: the columns and rows it does not cover
	 * are background, and each of its pixels is scale x scale, as the built-in font's are. */
	if (sg) {
		ST7735S_SetWindow(x, y, 6 * scale, 8 * scale);
		for (uint8_t row = 0; row < 8 * scale; row++) {
			for (uint8_t col = 0; col < 6 * scale; col++) {
				uint8_t gc = col / scale, gr = row / scale;
				int on = gc < sw && gr < sh && (sg[gc] >> gr) & 1;
				ST7735S_PushPixel(on ? fg : bg);
			}
		}
		ST7735S_End();
		return;
	}
#endif

#if UI_LANGUAGE == 9 && !CORE_BUILD
	if (fusion) {                        /* 6 x 12: one band with the Han characters beside it */
		draw_ascii12s(ASCII12_Glyph(u), x, y, fg, bg, scale);
		return;
	}
#endif
	/* 6 columns (5 + 1 spacing) by 8 rows, row-major as the panel expects */
	ST7735S_SetWindow(x, y, 6 * scale, 8 * scale);
	for (uint8_t row = 0; row < 8 * scale; row++) {
		for (uint8_t col = 0; col < 6 * scale; col++) {
			uint8_t gc = col / scale, gr = row / scale;
			int on = gc < 5 && (glyph[gc] >> gr) & 1;
			ST7735S_PushPixel(on ? fg : bg);
		}
	}
	ST7735S_End();
}

uint8_t UI_PrintString(const char *str, uint8_t x, uint8_t y, uint16_t fg, uint16_t bg, uint8_t scale)
{
#if UI_LANGUAGE != 9
	while (*str && x + 6 * scale <= LCD_WIDTH) {
		draw_char(
#if CORE_BUILD
		*str++
#else
		(char)FONT_Next(&str)
#endif
		, x, y, fg, bg, scale);
		x = (uint8_t)(x + 6 * scale);
	}
	return x;
#else
	while (*str) {
#if CORE_BUILD
		if (x + 6 * scale > LCD_WIDTH)
			break;
		draw_char(*str++, x, y, fg, bg, scale);
		x += 6 * scale;
#else
		int cjk = cjk_next(&str);
		if (cjk >= 0) {
			uint8_t cs = scale > 1 ? 1 : scale;
			uint8_t gb[CJK_GLYPH_BYTES];
			if (x + CJK_W * cs > LCD_WIDTH)
				break;
			if (!EXTFONT_Glyph(cjk, gb)) {
				draw_char('?', x, y, fg, bg, scale);
			} else
				draw_cjk(gb, x, y, fg, bg, scale);
			x += CJK_W * cs;
			continue;
		}
		if (x + 6 * scale > LCD_WIDTH)
			break;
		draw_char((char)FONT_Next(&str), x, y, fg, bg, scale);
		x += 6 * scale;
#endif
	}
	return x;
#endif
}

#if UI_LANGUAGE == 9
/* The same string, drawn at the 12 px face: Han in 12 x 12 cells, everything else in 6 x 12 half-width cells.
 * The built-in 5x7 letters are not used here, so punctuation sits on the Han baseline. */
#if CORE_BUILD                            /* the core is never patched: it keeps the built-in letters */
uint8_t UI_PrintString12(const char *str, uint8_t x, uint8_t y, uint16_t fg, uint16_t bg)
{
	return UI_PrintString(str, x, y, fg, bg, 1);
}
#else
/* The same face at a scale: 6 x 12 cells become 12 x 24 at scale 2, what the main screen's large line uses. */
uint8_t UI_PrintString12S(const char *str, uint8_t x, uint8_t y, uint16_t fg, uint16_t bg, uint8_t scale)
{
	while (*str) {
		int cjk = cjk_next(&str);

		if (cjk >= 0) {
			uint8_t cs = scale;              /* 12 x 12 doubled to 24 x 24, as the half-width cells are */
			uint8_t gb[CJK_GLYPH_BYTES];
			if (x + CJK_W * cs > LCD_WIDTH)
				break;
			if (!EXTFONT_Glyph(cjk, gb)) {
				draw_char('?', x, y, fg, bg, scale);
				x = (uint8_t)(x + CJK_W * cs);
				continue;
			}
			draw_cjk(gb, x, y, fg, bg, scale);
			x = (uint8_t)(x + CJK_W * cs);
			continue;
		}
		if (x + ASCII12_W * scale > LCD_WIDTH)
			break;
		draw_ascii12s(ASCII12_Glyph((unsigned char)*str++), x, y, fg, bg, scale);
		x = (uint8_t)(x + ASCII12_W * scale);
	}
	return x;
}

uint8_t UI_PrintString12(const char *str, uint8_t x, uint8_t y, uint16_t fg, uint16_t bg)
{
	while (*str) {
		int cjk = cjk_next(&str);

		if (cjk >= 0) {
			uint8_t gb[CJK_GLYPH_BYTES];
			if (x + CJK_W > LCD_WIDTH)
				break;
			if (!EXTFONT_Glyph(cjk, gb)) {
				draw_char('?', x, y, fg, bg, 1);
				x = (uint8_t)(x + CJK_W);
				continue;
			}
			draw_cjk(gb, x, y, fg, bg, 1);
			x = (uint8_t)(x + CJK_W);
			continue;
		}
		if (x + ASCII12_W > LCD_WIDTH)
			break;
		draw_ascii12(ASCII12_Glyph((unsigned char)*str++), x, y, fg, bg);
		x = (uint8_t)(x + ASCII12_W);
	}
	return x;
}

void UI_InkExtent(const char *str, uint8_t scale, uint8_t *left, uint8_t *width)
{
	int lo = 0x7FFF, hi = -1, cell = 0;

	while (*str) {
		int cjk = cjk_next(&str);

		if (cjk >= 0) {
			if (cell < lo)
				lo = cell;
			if (cell + CJK_W - 1 > hi)
				hi = cell + CJK_W - 1;
			cell += CJK_W;
			continue;
		}
		const uint8_t *g = ASCII12_Glyph((unsigned char)*str++);

		for (unsigned c = 0; c < ASCII12_W; c++)
			if (g[c * 2] || g[c * 2 + 1]) {
				if (cell + (int)c < lo)
					lo = cell + (int)c;
				if (cell + (int)c > hi)
					hi = cell + (int)c;
			}
		cell += ASCII12_W;
	}
	if (hi < 0) {
		*left = 0;
		*width = 0;
		return;
	}
	*left = (uint8_t)(lo * scale);
	*width = (uint8_t)((hi - lo + 1) * scale);
}
#endif
#endif

void UI_DrawIcon(const Icon_t *icon, uint8_t x, uint8_t y, uint16_t fg, uint16_t bg)
{
	uint8_t stride = (uint8_t)((icon->w + 7u) / 8u);

	if (x + icon->w > LCD_WIDTH || y + icon->h > LCD_HEIGHT)
		return;
	ST7735S_SetWindow(x, y, icon->w, icon->h);
	for (uint8_t row = 0; row < icon->h; row++)
		for (uint8_t col = 0; col < icon->w; col++)
			ST7735S_PushPixel((icon->bits[row * stride + col / 8u] >> (7u - col % 8u)) & 1u ? fg : bg);
	ST7735S_End();
}

uint8_t UI_PrintPadded(const char *str, uint8_t x, uint8_t y, uint16_t fg, uint16_t bg, uint8_t width)
{
#if CORE_BUILD
	char p[22];
	uint8_t i = 0;

	for (; i < width && i < sizeof p - 1 && str[i]; i++)
		p[i] = str[i];
	for (; i < width && i < sizeof p - 1; i++)
		p[i] = ' ';
	p[i] = 0;
#elif UI_LANGUAGE == 9
	char p[21 * 2 + 1];                   /* 21 columns; a Han character is 3 UTF-8 bytes */
	unsigned i = 0, cols = 0;

	if (width > 21)
		width = 21;
	/* Keep the raw UTF-8 bytes (the draw path decodes them), and pad by 6 px columns:
	 * ASCII=1, a Han character=2. A sequence that would cross the column budget is left out. */
	while (*str && cols < width) {
		const char *before = str;
		unsigned w = FONT_Columns(&str);

		if (cols + w > width)
			break;
		unsigned len = (unsigned)(str - before);
		if (i + len >= sizeof p)
			break;
		for (unsigned k = 0; k < len; k++)
			p[i + k] = before[k];
		i += len;
		cols += w;
	}
	while (cols < width && i + 1 < sizeof p) {
		p[i++] = ' ';
		cols++;
	}
	p[i] = 0;
#else
	char p[21 * 2 + 1];                   /* 21 characters, an accented one two bytes */
	unsigned i = 0, n = 0;

	if (width > 21)
		width = 21;
	while (n < width && *str) {
		unsigned char c = FONT_Next(&str);   /* folded: back as one byte, which reads the same */

		p[i++] = (char)c;
		n++;
	}
	while (n++ < width)
		p[i++] = ' ';
	p[i] = 0;
#endif
	return UI_PrintString(p, x, y, fg, bg, 1);
}

#if UI_LANGUAGE == 9

/* The same, at the 12 px face (6 px half-width columns, a Han character two of them). */
uint8_t UI_PrintPadded12(const char *str, uint8_t x, uint8_t y, uint16_t fg, uint16_t bg, uint8_t width)
{
#if CORE_BUILD
	char p[22];
	uint8_t i = 0;

	for (; i < width && i < sizeof p - 1 && str[i]; i++)
		p[i] = str[i];
	for (; i < width && i < sizeof p - 1; i++)
		p[i] = ' ';
	p[i] = 0;
#else
	char p[21 * 2 + 1];                   /* 21 columns; a Han character is 3 UTF-8 bytes */
	unsigned i = 0, cols = 0;

	if (width > 21)
		width = 21;
	/* Keep the raw UTF-8 bytes (the draw path decodes them), and pad by 6 px columns:
	 * ASCII=1, a Han character=2. A sequence that would cross the column budget is left out. */
	while (*str && cols < width) {
		const char *before = str;
		unsigned w = FONT_Columns(&str);

		if (cols + w > width)
			break;
		unsigned len = (unsigned)(str - before);
		if (i + len >= sizeof p)
			break;
		for (unsigned k = 0; k < len; k++)
			p[i + k] = before[k];
		i += len;
		cols += w;
	}
	while (cols < width && i + 1 < sizeof p) {
		p[i++] = ' ';
		cols++;
	}
	p[i] = 0;
#endif
	return UI_PrintString12(p, x, y, fg, bg);
}
#endif

char *UI_FormatDec(char *buf, uint32_t value, uint8_t digits)
{
	buf[digits] = 0;
	while (digits--) {
		buf[digits] = '0' + value % 10;
		value /= 10;
	}
	return buf;
}

char *UI_FormatHex(char *buf, uint32_t value, uint8_t digits)
{
	buf[digits] = 0;
	while (digits--) {
		buf[digits] = "0123456789ABCDEF"[value & 15];
		value >>= 4;
	}
	return buf;
}
