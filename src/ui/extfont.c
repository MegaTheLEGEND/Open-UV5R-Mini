/* Open-UV5R-Mini: the Chinese glyphs, read from the pack on the external flash (ui/extfont.h). */
#include "ui/extfont.h"
#include "module/shelf.h"

#define PACK_OFF     0x68u          /* ModHead_t 64 + AppDef_t 32 + the name "ZH FONT" and its 0 */
#define PACK_MAGIC   0x3146485Au    /* "ZHF1" */
#define PACK_VERSION 1u
#define PACK_BLOCK   32u

typedef struct {
	uint32_t magic;
	uint16_t version, count, block, index_off, table_off, glyphs_off;
} PackHead_t;
_Static_assert(sizeof(PackHead_t) == 16u, "PackHead_t is the pack's header (tools/gen_cjkfont.py writes it)");

static const ShelfApp_t *s_app;     /* the pack's shelf entry: every read goes through it */
static uint16_t s_count, s_nblocks, s_index, s_table, s_glyphs;
static uint8_t  s_ok, s_state;

static bool same(const char *a, const char *b)
{
	while (*a && *a == *b) {
		a++;
		b++;
	}
	return *a == *b;
}

static uint32_t u16at(const uint8_t *b) { return (uint32_t)b[0] | ((uint32_t)b[1] << 8); }

bool EXTFONT_Init(void)
{
	s_ok = false;
	s_state = 1u;
	s_app = 0;
	s_count = s_nblocks = s_index = s_table = s_glyphs = 0;
	for (int i = 0; (s_app = SHELF_App(i)) != 0; i++) {
		PackHead_t h;
		uint32_t img, nb;

		if (s_app->id != EXTFONT_SHELF_ID || !same(s_app->name, EXTFONT_SHELF_NAME))
			continue;
		img = s_app->size;
		s_state = 2u;                /* there is one, and it is not readable: a wrong pack for this build */
		if (img < PACK_OFF + sizeof h || img > MAP_BIG_LEN)
			break;
		SHELF_ReadHead(s_app, PACK_OFF, &h, sizeof h);
		if (h.magic != PACK_MAGIC || h.version != PACK_VERSION || h.block != PACK_BLOCK || !h.count)
			break;
		nb = (h.count + PACK_BLOCK - 1u) / PACK_BLOCK;
		if (h.index_off != PACK_OFF + sizeof h || h.table_off != (uint32_t)h.index_off + nb * 4u
		    || h.glyphs_off < h.table_off
		    || (uint32_t)h.glyphs_off + (uint32_t)h.count * EXTFONT_GLYPH_BYTES > img)
			break;
		s_count = h.count;
		s_nblocks = (uint16_t)nb;
		s_index = h.index_off;
		s_table = h.table_off;
		s_glyphs = h.glyphs_off;
		s_ok = true;
		s_state = 0u;
		break;
	}
	if (!s_ok)
		s_app = 0;
	return s_ok;
}

bool EXTFONT_Ok(void) { return s_ok; }
int  EXTFONT_Count(void) { return s_ok ? (int)s_count : 0; }
uint8_t EXTFONT_State(void) { return s_state; }

int EXTFONT_Lookup(uint32_t cp)
{
	uint8_t b[2], buf[2 + (PACK_BLOCK - 1u) * 3u];
	uint32_t lo = 0, hi, blk, off, len, end, v, p = 2;

	if (!s_ok || cp > 0xFFFFu)
		return -1;
	hi = s_nblocks;
	while (lo < hi) {                /* the last block whose first code point is <= cp */
		uint32_t mid = (lo + hi) / 2u;

		SHELF_ReadHead(s_app, (uint32_t)s_index + mid * 4u, b, 2u);
		if (u16at(b) <= cp)
			lo = mid + 1u;
		else
			hi = mid;
	}
	if (!lo)
		return -1;
	blk = lo - 1u;
	SHELF_ReadHead(s_app, (uint32_t)s_index + blk * 4u + 2u, b, 2u);
	off = u16at(b);
	end = (uint32_t)s_glyphs - s_table;
	if (off >= end)
		return -1;
	if (blk + 1u < s_nblocks) {
		SHELF_ReadHead(s_app, (uint32_t)s_index + (blk + 1u) * 4u + 2u, b, 2u);
		if (u16at(b) <= off || u16at(b) > end)
			return -1;
		len = u16at(b) - off;
	} else
		len = end - off;
	if (!len || len > sizeof buf)
		return -1;
	SHELF_ReadHead(s_app, (uint32_t)s_table + off, buf, len);
	v = u16at(buf);
	for (uint32_t k = 0; k < PACK_BLOCK && blk * PACK_BLOCK + k < s_count; k++) {
		if (k) {
			uint32_t d;

			if (p >= len)
				return -1;
			d = buf[p++];
			if (d == 0xFFu) {
				if (p + 1u >= len)
					return -1;
				d = u16at(buf + p);
				p += 2u;
			}
			v += d;
		}
		if (v == cp)
			return (int)(blk * PACK_BLOCK + k);
		if (v > cp)
			return -1;
	}
	return -1;
}

bool EXTFONT_Glyph(int idx, uint8_t *out)
{
	if (!s_ok || idx < 0 || (uint32_t)idx >= s_count)
		return false;
	SHELF_ReadHead(s_app, (uint32_t)s_glyphs + (uint32_t)idx * EXTFONT_GLYPH_BYTES, out, EXTFONT_GLYPH_BYTES);
	return true;
}
