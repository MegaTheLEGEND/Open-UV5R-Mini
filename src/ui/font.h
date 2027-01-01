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
/* The Cyrillic capitals, U+0410..U+042F, as one byte each: 0x80..0x9F. The Russian build's words are stored so (lang/ru.h),
 * which keeps a letter one byte and one column; text in UTF-8 reads as the same bytes. */
#define FONT_CYR_FIRST   0x80
#define FONT_CYR_N       32
/* The Turkish capitals G with a breve, I with a dot and S with a cedilla: 0x01..0x03, last in the tables. A small i is
 * drawn as I in every language: Turkish text for the screen is written in capitals. */
#define FONT_TUR_FIRST   0x01
#define FONT_TUR_N       3
extern const uint8_t gFont5x7Latin[FONT_LATIN_LAST - FONT_LATIN_FIRST + 1 + FONT_EXT_N + FONT_CYR_N + FONT_TUR_N][5];

/* the character a font draws for c: the capital of a small letter; '?' for what no font has */
static inline unsigned char FONT_Fold(unsigned char c)
{
	if ((c >= 'a' && c <= 'z') || (c >= 0xE0 && c <= 0xFE && c != 0xF7))
		return (unsigned char)(c - 0x20);
	if (c == 0xFF)                       /* y with two dots has no Latin-1 capital */
		return 'Y';
	if ((c >= FONT_FIRST && c <= FONT_LAST) || (c >= FONT_LATIN_FIRST && c <= FONT_LATIN_LAST)
	    || (c >= FONT_EXT_FIRST && c < FONT_EXT_FIRST + FONT_EXT_N)
	    || (c >= FONT_CYR_FIRST && c < FONT_CYR_FIRST + FONT_CYR_N)
	    || (c >= FONT_TUR_FIRST && c < FONT_TUR_FIRST + FONT_TUR_N))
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
			if (low == 0x1E || low == 0x1F)
				at = FONT_TUR_FIRST;
			else if (low == 0x30)
				at = FONT_TUR_FIRST + 1;
			else if (low == 0x31)         /* the small i without a dot */
				at = 'I';
			else if (low == 0x5E || low == 0x5F)
				at = FONT_TUR_FIRST + 2;
			c = at;
		} else if (c == 0xD0 || c == 0xD1) {          /* U+0400..U+047F: capitals, then small letters */
			unsigned low = (c & 1u) << 6 | (next & 0x3Fu);

			if (low >= 0x10 && low < 0x50)
				c = FONT_CYR_FIRST + (low - 0x10) % FONT_CYR_N;
			else
				c = low == 0x01 || low == 0x51 ? FONT_CYR_FIRST + 5 : '?';   /* IO as IE */
		} else {
			c = '?';
		}
	}
	*s = (const char *)p;
	return FONT_Fold((unsigned char)c);
}

#if UI_LANGUAGE == 9
/* Width of one UTF-8 sequence in 6 px columns: ASCII/Latin/Cyrillic = 1, CJK and full-width = 2.
 * Advances *s past the sequence. Used for centring, right alignment and padding; the draw path still
 * uses FONT_Next for the single-byte scripts and the CJK branch in helper.c for Han characters. */
static inline unsigned FONT_Columns(const char **s)
{
	const unsigned char *p = (const unsigned char *)*s;
	unsigned c = *p++;
	unsigned w = 1;

	if (c >= 0xC2 && c <= 0xF4 && (*p & 0xC0) == 0x80) {
		unsigned more = c >= 0xF0 ? 3u : c >= 0xE0 ? 2u : 1u;
		unsigned cp;

		if (more == 1u) {
			cp = ((c & 0x1Fu) << 6) | (*p & 0x3Fu);
		} else if (more == 2u) {
			cp = ((c & 0x0Fu) << 12) | ((*p & 0x3Fu) << 6) | (p[1] & 0x3Fu);
			p += 2;                      /* a three byte sequence: past both continuation bytes */
		} else {
			cp = ((c & 0x07u) << 18) | ((*p & 0x3Fu) << 12) | ((p[1] & 0x3Fu) << 6) | (p[2] & 0x3Fu);
			p += 2;
		}
		/* CJK Unified Ideographs, CJK punctuation and full-width forms take two columns. */
		if (cp >= 0x2E80u)
			w = 2;
	}
	*s = (const char *)p;
	return w;
}

/* How many 6 px columns a string occupies on the screen (CJK = 2). What to centre and pad by,
 * in place of its length in bytes. For the built-in single-byte scripts this equals the character count. */
static inline unsigned FONT_Length(const char *s)
{
	unsigned n = 0;

	while (s && *s)
		n += FONT_Columns(&s);
	return n;
}

/* 1 if the string contains a CJK/full-width character (two columns), else 0. */
static inline int FONT_HasCJK(const char *s)
{
	while (s && *s) {
		const char *p = s;
		if (FONT_Columns(&p) == 2)
			return 1;
		s = p;
	}
	return 0;
}

#else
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

#endif

/* of a folded character, its place in a table of 0x20..0x5F, 0xC0..0xDF, 0x0F..0x1F, 0x80..0x9F, then 0x01..0x03 */
static inline unsigned FONT_Index(unsigned char c)
{
	if (c < FONT_TUR_FIRST + FONT_TUR_N)
		return (unsigned)c - FONT_TUR_FIRST + 96u + FONT_EXT_N + FONT_CYR_N;
	if (c < FONT_FIRST)
		return (unsigned)c - FONT_EXT_FIRST + 96u;
	if (c >= FONT_CYR_FIRST && c < FONT_CYR_FIRST + FONT_CYR_N)
		return (unsigned)c - FONT_CYR_FIRST + 96u + FONT_EXT_N;
	return c <= FONT_LAST ? (unsigned)c - FONT_FIRST : (unsigned)c - FONT_LATIN_FIRST + 64u;
}

/* of a folded character, the plain letter, for what only has those (a font of one's own, the PC's copy of the screen) */
static inline char FONT_Plain(unsigned char c)
{
	if (c < FONT_TUR_FIRST + FONT_TUR_N)
		return "GIS"[c - FONT_TUR_FIRST];
	if (c < FONT_FIRST)
		return "ACCDEELNNRSSTUZZZ"[c - FONT_EXT_FIRST];
	if (c >= FONT_CYR_FIRST && c < FONT_CYR_FIRST + FONT_CYR_N)
		return "ABVGDEZZIJKLMNOPRSTUFHCCSS'Y'EUA"[c - FONT_CYR_FIRST];
	return c < FONT_LATIN_FIRST ? (char)c : "AAAAAAACEEEEIIIIDNOOOOOXOUUUUYPS"[c - FONT_LATIN_FIRST];
}

#endif
