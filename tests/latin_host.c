/* PC test of the reading of text (src/ui/font.h). */
#include <stdio.h>
#include <string.h>
#include "ui/font.h"

static int fails;

/* text reads as these folded characters */
static void reads(const char *text, const char *as, const char *what)
{
	char got[32];
	unsigned n = 0;
	const char *s = text;

	while (*s && n < sizeof got - 1)
		got[n++] = (char)FONT_Next(&s);
	got[n] = 0;
	int ok = !strcmp(got, as) && FONT_Length(text) == strlen(as);
	fails += !ok;
	printf("%s %s\n", ok ? "ok  " : "FAIL", what);
}

int main(void)
{
	reads("Hello", "HELLO", "small letters are capitals");
	reads("\xC3\x85\xC3\xA5", "\xC5\xC5", "UTF-8: A with a ring, both cases");
	reads("\xC5\xE5!", "\xC5\xC5!", "Latin-1 bytes, the same");
	reads("\xC3\x9F\xC3\xBF", "\xDFY", "sharp s, y with two dots");
	reads("a\xE2\x82\xAC" "b", "A?B", "a euro sign is one question mark");
	reads("\xF0\x9F\x98\x80.", "?.", "an emoji is one");
	reads("\xC4\x85\xC4\x84", "\x0F\x0F", "Polish: A with a tail, both cases");
	reads("\xC5\x81\xC5\xBC\xC3\x93", "\x15\x1E\xD3", "Polish: L with a stroke, Z with a dot, O with an acute");
	reads("\xC4\x8C\xC4\x8E\xC4\x9A\xC5\x87\xC5\x98\xC5\xA0\xC5\xA4\xC5\xAE\xC5\xBD", "\x11\x12\x14\x17\x18\x1A\x1B\x1C\x1F", "Czech capitals");
	reads("\xC4\x8D\xC4\x8F\xC4\x9B\xC5\x88\xC5\x99\xC5\xA1\xC5\xA5\xC5\xAF\xC5\xBE", "\x11\x12\x14\x17\x18\x1A\x1B\x1C\x1F", "Czech small letters");
	{
		const char *s = "\xC4\x84\xC4\x86\xC4\x8C\xC4\x8E\xC4\x98\xC4\x9A\xC5\x81\xC5\x83\xC5\x87\xC5\x98\xC5\x9A\xC5\xA0\xC5\xA4\xC5\xAE\xC5\xB9\xC5\xBB\xC5\xBD";
		char plain[FONT_EXT_N + 1] = "";
		int ok = 1;

		for (unsigned i = 0; i < FONT_EXT_N; i++) {
			unsigned char c = FONT_Next(&s);
			plain[i] = FONT_Plain(c);
			ok &= FONT_Index(c) == 96u + i;
		}
		ok &= !*s && !strcmp(plain, "ACCDEELNNRSSTUZZZ");
		fails += !ok;
		printf("%s Polish and Czech: the plain letters, and the places in the tables\n", ok ? "ok  " : "FAIL");
	}
	reads("\xD0\x90\xD0\xB0\xD0\xAF\xD1\x8F\xD1\x80", "\x80\x80\x9F\x9F\x90", "Russian: both cases");
	reads("\xC4\x9E\xC4\x9F\xC4\xB0\xC4\xB1\xC5\x9E\xC5\x9F", "\x01\x01\x02I\x03\x03", "Turkish: both cases, and i without a dot as I");
	{
		int ok = FONT_Index(1) == 145 && FONT_Index(3) == 147 && FONT_Plain(1) == 'G' && FONT_Plain(2) == 'I' && FONT_Plain(3) == 'S';
		fails += !ok;
		printf("%s Turkish: the plain letters, and the places in the tables\n", ok ? "ok  " : "FAIL");
	}
	reads("\x80\x9F\xD0\x81\xD1\x91", "\x80\x9F\x85\x85", "the one-byte codes of ru.h, and IO as IE");
	reads("\xC4\x9C" "x", "?X", "a letter the fonts do not have is one");
	reads("\xC3", "\xC3", "a cut-off string does not run past its end");
	printf(fails ? "latin_host: %d FAILED\n" : "latin_host: all passed\n", fails);
	return fails != 0;
}
