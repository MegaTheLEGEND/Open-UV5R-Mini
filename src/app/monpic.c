/* Open-UV5R-Mini: the picture on the LCD, for the remote control. See app/monpic.h. */
#include "app/monpic.h"

#define TILES 256u
#define COLORS 16u

bool gPicOn;

static uint8_t  s_bits[TILES][16];
static uint16_t s_pal[TILES];            /* four bits for each of the pixel values 0-3 */
static uint8_t  s_dirty[TILES / 8u];
static uint16_t s_color[COLORS];         /* RGB565 */
static uint8_t  s_n;                     /* colours in use */
static uint16_t s_last;                  /* the last colour looked up, and its number */
static uint8_t  s_last_i;
static uint8_t  s_wx, s_wy, s_ww, s_wh, s_cx, s_cy;

static uint32_t apart(uint16_t a, uint16_t b)
{
	int r = (a >> 11) - (b >> 11), g = ((a >> 5) & 63) - ((b >> 5) & 63), l = (a & 31) - (b & 31);
	return (uint32_t)(4 * r * r + g * g + 4 * l * l);
}

static uint8_t color_no(uint16_t c)
{
	uint8_t best = 0;

	if (c == s_last)
		return s_last_i;
	for (uint8_t i = 0; i < s_n; i++) {
		if (s_color[i] == c) {
			best = i;
			goto found;
		}
		if (apart(s_color[i], c) < apart(s_color[best], c))
			best = i;
	}
	if (s_n < COLORS) {
		s_color[s_n] = c;
		best = s_n++;
	}
found:
	s_last = c;
	s_last_i = best;
	return best;
}

static uint8_t pal(uint8_t t, uint8_t v) { return (uint8_t)(s_pal[t] >> (4u * v) & 15u); }

static void pixel(uint8_t x, uint8_t y, uint8_t c)
{
	uint8_t t, *b, sh, v, used = 0;

	if (x > 127u || y > 127u)
		return;
	t = (uint8_t)((y >> 3) * 16u + (x >> 3));
	b = &s_bits[t][(y & 7u) * 2u + ((x >> 2) & 1u)];
	sh = (uint8_t)((x & 3u) * 2u);
	if (pal(t, *b >> sh & 3u) == c)
		return;
	for (v = 0; v < 4u && pal(t, v) != c; v++)
		;
	if (v == 4u) {                       /* a value none of the tile's pixels has now becomes this colour */
		*b = (uint8_t)(*b & ~(3u << sh));
		for (unsigned i = 0; i < 64u; i++)
			if (i != (y & 7u) * 8u + (x & 7u))
				used |= (uint8_t)(1u << (s_bits[t][i / 4u] >> (i % 4u * 2u) & 3u));
		for (v = 0; v < 4u && (used >> v & 1u); v++)
			;
		if (v < 4u)
			s_pal[t] = (uint16_t)((s_pal[t] & ~(15u << (4u * v))) | (unsigned)c << (4u * v));
		else {                           /* a fifth colour: the nearest */
			v = 0;
			for (uint8_t i = 1; i < 4u; i++)
				if (apart(s_color[pal(t, i)], s_color[c]) < apart(s_color[pal(t, v)], s_color[c]))
					v = i;
		}
	}
	*b = (uint8_t)((*b & ~(3u << sh)) | (unsigned)v << sh);
	s_dirty[t >> 3] |= (uint8_t)(1u << (t & 7u));
}

void PIC_All(void)
{
	for (unsigned i = 0; i < sizeof s_dirty; i++)
		s_dirty[i] = 0xFF;
}

void PIC_Start(void)
{
	for (unsigned t = 0; t < TILES; t++) {
		s_pal[t] = 0;
		for (unsigned i = 0; i < 16u; i++)
			s_bits[t][i] = 0;
	}
	s_color[0] = s_last = 0;
	s_last_i = 0;
	s_n = 1;
	s_ww = s_wh = 0;
	PIC_All();
	gPicOn = true;
}

void PIC_Stop(void) { gPicOn = false; }

void PIC_Window(uint8_t x, uint8_t y, uint8_t w, uint8_t h)
{
	s_wx = x;
	s_wy = y;
	s_ww = w;
	s_wh = h;
	s_cx = s_cy = 0;
}

void PIC_Push(uint16_t color)
{
	if (s_cy >= s_wh)
		return;
	pixel((uint8_t)(s_wx + s_cx), (uint8_t)(s_wy + s_cy), color_no(color));
	if (++s_cx >= s_ww) {
		s_cx = 0;
		s_cy++;
	}
}

void PIC_Fill(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint16_t color)
{
	uint8_t c = color_no(color);

	for (unsigned j = y; j < (unsigned)y + h && j < 128u; j++)
		for (unsigned i = x; i < (unsigned)x + w && i < 128u; i++)
			pixel((uint8_t)i, (uint8_t)j, c);
}

bool PIC_Dirty(void)
{
	for (unsigned i = 0; i < sizeof s_dirty; i++)
		if (s_dirty[i])
			return true;
	return false;
}

static char *hexd(char *o, unsigned v, unsigned n)
{
	while (n--)
		*o++ = "0123456789ABCDEF"[v >> (4u * n) & 15u];
	return o;
}

void PIC_PaletteLine(char *o)
{
	*o++ = 'p';
	for (unsigned i = 0; i < s_n; i++)
		o = hexd(o, s_color[i], 4);
	*o = 0;
}

bool PIC_TileLine(char *o, unsigned max, unsigned *tiles)
{
	static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	char *start = o;

	*o++ = 't';
	for (unsigned t = 0; t < TILES && *tiles && (unsigned)(o - start) + 30u <= max; t++) {
		const uint8_t *b = s_bits[t];
		uint8_t first = pal((uint8_t)t, b[0] & 3u);
		bool solid = true;

		if (!(s_dirty[t >> 3] >> (t & 7u) & 1u))
			continue;
		s_dirty[t >> 3] = (uint8_t)(s_dirty[t >> 3] & ~(1u << (t & 7u)));
		for (unsigned i = 0; i < 64u && solid; i++)
			solid = pal((uint8_t)t, b[i / 4u] >> (i % 4u * 2u) & 3u) == first;
		*o++ = ' ';
		o = hexd(o, t, 2);
		if (solid) {
			o = hexd(o, first, 1);
			continue;
		}
		(*tiles)--;
		o = hexd(o, s_pal[t], 4);
		for (unsigned i = 0; i < 16u; i += 3u) {
			uint32_t v = (uint32_t)b[i] << 16 | (i + 1u < 16u ? (uint32_t)b[i + 1u] << 8 : 0u)
			             | (i + 2u < 16u ? b[i + 2u] : 0u);
			*o++ = B64[v >> 18 & 63u];
			*o++ = B64[v >> 12 & 63u];
			if (i + 1u < 16u)
				*o++ = B64[v >> 6 & 63u];
			if (i + 2u < 16u)
				*o++ = B64[v & 63u];
		}
	}
	*o = 0;
	return o - start > 1;
}
