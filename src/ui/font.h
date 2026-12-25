/* Open-UV5R-Mini: 5x7 font, ASCII 0x20..0x5F (lowercase is drawn as uppercase), and the Latin-1 capitals 0xC0..0xDF
 * (not in the core image). Strings are read as UTF-8 (FONT_Next); a lone byte of 0x80 and up is taken as Latin-1. */
#ifndef UI_FONT_H
#define UI_FONT_H

#include <stdint.h>

#define FONT_FIRST 0x20
#define FONT_LAST  0x5F

extern const uint8_t gFont5x7[FONT_LAST - FONT_FIRST + 1][5];

#define FONT_LATIN_FIRST 0xC0
#define FONT_LATIN_LAST  0xDF
/* The Polish capitals (A E with a tail; C N S Z with an acute; L with a stroke; Z with a dot) have no byte of their own
 * in Latin-1: a folded character 0x10..0x17 is one of them. Not 0x80 and up, which would read as part of UTF-8. */
#define FONT_PL_FIRST    0x10
#define FONT_PL_N        8
extern const uint8_t gFont5x7Latin[FONT_LATIN_LAST - FONT_LATIN_FIRST + 1 + FONT_PL_N][5];

/* the character a font draws for c: the capital of a small letter; '?' for what no font has */
static inline unsigned char FONT_Fold(unsigned char c)
{
	if ((c >= 'a' && c <= 'z') || (c >= 0xE0 && c <= 0xFE && c != 0xF7))
		return (unsigned char)(c - 0x20);
	if (c == 0xFF)                       /* y with two dots has no Latin-1 capital */
		return 'Y';
	if ((c >= FONT_FIRST && c <= FONT_LAST) || (c >= FONT_LATIN_FIRST && c <= FONT_LATIN_LAST)
	    || (c >= FONT_PL_FIRST && c < FONT_PL_FIRST + FONT_PL_N))
		return c;
	return '?';
}

/* The next character of a string, folded, and *s moved past it. Every text function reads with this, so text from anywhere
 * (a source file, a phone's message) shows as it is written, as far as the fonts have the letters. A character the fonts
 * do not have is one '?', however many bytes it takes. */
static inline unsigned char FONT_Next(const char **s)
{
	const unsigned char *p = (const unsigned char *)*s;
	unsigned c = *p++;

	if (c >= 0xC2 && c <= 0xF4 && (*p & 0xC0) == 0x80) {
		unsigned next = *p, more = c >= 0xF0 ? 3u : c >= 0xE0 ? 2u : 1u;

		while (more-- && (*p & 0xC0) == 0x80)
			p++;
		if (c == 0xC3) {
			c = 0xC0u + (next & 0x3Fu);
		} else if (c == 0xC4 || c == 0xC5) {          /* Polish, both cases: U+0104..U+017C */
			static const struct { unsigned char lead, cap, small; } PL[FONT_PL_N] = {
				{ 0xC4, 0x84, 0x85 }, { 0xC4, 0x86, 0x87 }, { 0xC4, 0x98, 0x99 }, { 0xC5, 0x81, 0x82 },
				{ 0xC5, 0x83, 0x84 }, { 0xC5, 0x9A, 0x9B }, { 0xC5, 0xB9, 0xBA }, { 0xC5, 0xBB, 0xBC } };
			unsigned at = '?';

			for (unsigned i = 0; i < FONT_PL_N; i++)
				if (c == PL[i].lead && (next == PL[i].cap || next == PL[i].small))
					at = FONT_PL_FIRST + i;
			c = at;
		} else {
			c = '?';
		}
	}
	*s = (const char *)p;
	return FONT_Fold((unsigned char)c);
}

/* how many characters a string is on the screen: what to centre and pad by, in place of its length in bytes */
static inline unsigned FONT_Length(const char *s)
{
	unsigned n = 0;

	while (s && *s) {
		(void)FONT_Next(&s);
		n++;
	}
	return n;
}

/* of a folded character, its place in a table of 0x20..0x5F then 0xC0..0xDF */
static inline unsigned FONT_Index(unsigned char c)
{
	if (c < FONT_FIRST)
		return (unsigned)c - FONT_PL_FIRST + 96u;
	return c <= FONT_LAST ? (unsigned)c - FONT_FIRST : (unsigned)c - FONT_LATIN_FIRST + 64u;
}

/* of a folded character, the plain letter, for what only has those (a font of one's own, the PC's copy of the screen) */
static inline char FONT_Plain(unsigned char c)
{
	if (c < FONT_FIRST)
		return "ACELNSZZ"[c - FONT_PL_FIRST];
	return c < FONT_LATIN_FIRST ? (char)c : "AAAAAAACEEEEIIIIDNOOOOOXOUUUUYPS"[c - FONT_LATIN_FIRST];
}

#endif
