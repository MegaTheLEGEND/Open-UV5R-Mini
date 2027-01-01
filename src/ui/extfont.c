/* Open-UV5R-Mini: Chinese glyph lookup over the embedded table (ui/extfont.h).
 *
 * The glyph subset lives in .rodata (ui/cjk_table.c), so a lookup is a binary search in mapped flash:
 * no external flash transfer and no cache. */
#include "ui/extfont.h"
#include "ui/cjk_table.h"

bool EXTFONT_Init(void) { return CJK_EMBED_COUNT > 0; }
bool EXTFONT_Ok(void) { return CJK_EMBED_COUNT > 0; }
int EXTFONT_Count(void) { return CJK_EMBED_COUNT; }
uint8_t EXTFONT_State(void) { return CJK_EMBED_COUNT > 0 ? 0u : 3u; }

int EXTFONT_Lookup(uint32_t cp)
{
	int lo = 0, hi = CJK_EMBED_COUNT - 1;

	if (cp > 0xFFFFu)
		return -1;
	while (lo <= hi) {
		int mid = lo + (hi - lo) / 2;
		uint16_t v = gCjkCp[mid];

		if (v == (uint16_t)cp)
			return mid;
		if (v < (uint16_t)cp)
			lo = mid + 1;
		else
			hi = mid - 1;
	}
	return -1;
}

bool EXTFONT_Glyph(int idx, uint8_t *out)
{
	if (idx < 0 || idx >= CJK_EMBED_COUNT)
		return false;
	const uint8_t *g = gCjkGlyphs + (unsigned)idx * EXTFONT_GLYPH_BYTES;

	for (unsigned i = 0; i < EXTFONT_GLYPH_BYTES; i++)
		out[i] = g[i];
	return true;
}
