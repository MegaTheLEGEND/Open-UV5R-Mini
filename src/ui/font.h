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
/* The Polish and Czech capitals that Latin-1 does not have, in the order of their code points: a folded character
 * 0x0F..0x1F is one of them. Not 0x80 and up, which would read as part of UTF-8. All 17 places are taken. */
#define FONT_EXT_FIRST   0x0F
#define FONT_EXT_N       17
extern const uint8_t gFont5x7Latin[FONT_LATIN_LAST - FONT_LATIN_FIRST + 1 + FONT_EXT_N][5];

/* the character a font draws for c: the capital of a small letter; '?' for what no font has */
static inline unsigned char FONT_Fold(unsigned char c)
{
	if ((c >= 'a' && c <= 'z') || (c >= 0xE0 && c <= 0xFE && c != 0xF7))
		return (unsigned char)(c - 0x20);
	if (c == 0xFF)                       /* y with two dots has no Latin-1 capital */
		return 'Y';
	if ((c >= FONT_FIRST && c <= FONT_LAST) || (c >= FONT_LATIN_FIRST && c <= FONT_LATIN_LAST)
	    || (c >= FONT_EXT_FIRST && c < FONT_EXT_FIRST + FONT_EXT_N))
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
		} else if (c == 0xC4 || c == 0xC5) {          /* U+0100..U+017F: the capitals' low bytes; a small letter is one more */
			static const unsigned char EXT[FONT_EXT_N] = { 0x04, 0x06, 0x0C, 0x0E, 0x18, 0x1A, 0x41, 0x43, 0x47,
			                                               0x58, 0x5A, 0x60, 0x64, 0x6E, 0x79, 0x7B, 0x7D };
			unsigned low = (c & 1u) << 6 | (next & 0x3Fu), at = '?';

			for (unsigned i = 0; i < FONT_EXT_N; i++)
				if (low == EXT[i] || low == EXT[i] + 1u)
					at = FONT_EXT_FIRST + i;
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

/* of a folded character, its place in a table of 0x20..0x5F, 0xC0..0xDF, then 0x0F..0x1F */
static inline unsigned FONT_Index(unsigned char c)
{
	if (c < FONT_FIRST)
		return (unsigned)c - FONT_EXT_FIRST + 96u;
	return c <= FONT_LAST ? (unsigned)c - FONT_FIRST : (unsigned)c - FONT_LATIN_FIRST + 64u;
}

/* of a folded character, the plain letter, for what only has those (a font of one's own, the PC's copy of the screen) */
static inline char FONT_Plain(unsigned char c)
{
	if (c < FONT_FIRST)
		return "ACCDEELNNRSSTUZZZ"[c - FONT_EXT_FIRST];
	return c < FONT_LATIN_FIRST ? (char)c : "AAAAAAACEEEEIIIIDNOOOOOXOUUUUYPS"[c - FONT_LATIN_FIRST];
}

#endif
