/* Open-UV5R-Mini: the key help as a table (ui/screen_help.h). */
#include <stdbool.h>
#include "lang/lang.h"
#include "ui/screen_help.h"
#include "driver/st7735s.h"
#include "ui/font.h"
#include "ui/helper.h"
#include "ui/status.h"
#include "ui/theme.h"

#if UI_LANGUAGE == 9
#define KEY_COLS  8u                /* 6 px columns of the keys column ("UP/DN" is five) */
#define ACT_COLS  12u               /* ... and of what they do: six Han, to the right edge */
#define NOTE_COLS 21u
#define ACT_X     56u
#define ROW_Y     14u              /* 1 px under the title bar */
#define ROW_H     14u               /* 12 px face + 1 px above and below */
#define TEXT_DY   1u                /* the face sits one px down inside its 14 px row */
#define HELP_DY    TEXT_DY
#define HELP_BUF   (NOTE_COLS * 3u + 1u)
#else
#define KEY_COLS  9u                /* characters of the keys column */
#define ACT_COLS  11u               /* ... and of what they do */
#define NOTE_COLS 20u
#define ACT_X     60u
#define ROW_Y     13u
#define ROW_H     11u
#define HELP_DY    2u
#define HELP_BUF   (NOTE_COLS + 1u)
#endif
static const char *const KEY_WORDS[] = { "MENU", "EXIT", "UP", "DN", "DOWN", "UP/DN", "UP/DOWN", "LAMP", "PTT", "HOLD",
                                         "TAP", "F", "A/B", "V/M", "X2" };

static bool is_digit(char c) { return c >= '0' && c <= '9'; }

/* is s[0..n) the name of a key */
static bool key_word(const char *s, unsigned n)
{
	if (n == 1u && (is_digit(s[0]) || s[0] == '*' || s[0] == '#' || s[0] == '='))
		return true;
	if (n == 3u && is_digit(s[0]) && s[1] == '-' && is_digit(s[2]))
		return true;
	for (unsigned i = 0; i < sizeof KEY_WORDS / sizeof *KEY_WORDS; i++) {
		const char *w = KEY_WORDS[i];
		unsigned k = 0;

		while (k < n && w[k] && w[k] == s[k])
			k++;
		if (k == n && !w[k])
			return true;
	}
	return false;
}

/* How much of the line s[0..n) is key names (to the end of the last one). 0: a note. Two spaces or more after a key
 * name end the keys: what follows is the action even if it begins like one ("1 7     SCAN STEP", "#  F ON/OFF"). */
static unsigned keys_in(const char *s, unsigned n)
{
	unsigned i = 0, end = 0;

	while (i < n) {
		unsigned j = i;

		while (j < n && s[j] != ' ')
			j++;
		if (!key_word(s + i, j - i))
			break;
		end = j;
		for (i = j; i < n && s[i] == ' ';)
			i++;
		if (i - j >= 2u)
			break;
	}
	return end;
}

/* The next row's worth of s[*at..n), at most `cols` 6 px columns (a Han character is two), split at a space
 * where there is one. */
#if UI_LANGUAGE == 9
static unsigned take(const char *s, unsigned n, unsigned *at, unsigned cols, char *out)
{
	unsigned i = *at, j, w = 0, cut = 0;

	while (i < n && s[i] == ' ')
		i++;
	j = i;
	while (j < n) {
		const char *q = s + j;
		unsigned cw = FONT_Columns(&q);
		unsigned next = (unsigned)(q - s);

		if (w + cw > cols)
			break;
		w += cw;
		if (s[j] == ' ')
			cut = j;
		j = next;
	}
	if (j < n && cut > i)                    /* cut back to the last space of the row */
		j = cut;
	*at = j;
	{
		unsigned len = j - i;

		while (len && s[i + len - 1u] == ' ')
			len--;
		for (unsigned k = 0; k < len; k++)
			out[k] = s[i + k];
		out[len] = 0;
		return len;
	}
}
#else
/* The next row's worth of s[*at..n), at most `cols` characters, split at a space where there is one. */
static unsigned take(const char *s, unsigned n, unsigned *at, unsigned cols, char *out)
{
	unsigned i = *at, len, cut;

	while (i < n && s[i] == ' ')
		i++;
	len = n - i;
	if (len > cols) {
		for (cut = cols; cut && s[i + cut] != ' ';)
			cut--;
		len = cut ? cut : cols;
	}
	*at = i + len;
	while (len && s[i + len - 1u] == ' ')
		len--;
	for (unsigned k = 0; k < len; k++)
		out[k] = s[i + k];
	out[len] = 0;
	return len;
}
#endif

static bool left(const char *s, unsigned n, unsigned at)
{
	while (at < n)
		if (s[at++] != ' ')
			return true;
	return false;
}

static void table(const char *p, unsigned top, unsigned *row)
{
	bool note = true;               /* what an indented line continues */

	while (p && *p) {
		unsigned n = 0, k, kat = 0, aat = 0;
		bool first = true, indented = *p == ' ';

		while (p[n] && p[n] != '\n')
			n++;
		k = indented ? 0u : keys_in(p, n);
		if (!indented)
			note = !k;
		const char *act = p + k;
		unsigned an = n - k;
		/* a line of key names alone ("TAP", "SCAN") is a heading */
		bool head = k && !left(act, an, 0);

		if (head)
			note = true;
		while (n && (first || left(p, k, kat) || left(act, an, aat))) {
			bool on = *row >= top && *row < top + UI_HELP_ROWS;
			uint8_t y = (uint8_t)(ROW_Y + (*row - top) * ROW_H);
			char b[HELP_BUF];

			if (note) {
				take(p, n, &aat, NOTE_COLS, b);
				if (on)
#if UI_LANGUAGE == 9
					UI_PrintString12(b, 2, (uint8_t)(y + HELP_DY), COLOR_DIM, COLOR_BG);
#else
					UI_PrintString(b, 2, (uint8_t)(y + HELP_DY), COLOR_DIM, COLOR_BG, 1);
#endif
			} else {
				bool key = take(p, k, &kat, KEY_COLS, b) != 0;

				if (on) {
					if (first)
						ST7735S_FillRect(0, y, 124, 1, COLOR_FAINT);
					if (key)
#if UI_LANGUAGE == 9
						UI_PrintString12(b, 2, (uint8_t)(y + HELP_DY), COLOR_INFO, COLOR_BG);
#else
						UI_PrintString(b, 2, (uint8_t)(y + HELP_DY), COLOR_INFO, COLOR_BG, 1);
#endif
					ST7735S_FillRect(ACT_X - 3, y, 1, ROW_H, COLOR_FAINT);
				}
				take(act, an, &aat, ACT_COLS, b);
				if (on)
#if UI_LANGUAGE == 9
					UI_PrintString12(b, ACT_X, (uint8_t)(y + HELP_DY), COLOR_TEXT, COLOR_BG);
#else
					UI_PrintString(b, ACT_X, (uint8_t)(y + HELP_DY), COLOR_TEXT, COLOR_BG, 1);
#endif
			}
			(*row)++;
			first = false;
		}
		p += n;
		if (*p)
			p++;
	}
}

static unsigned s_top, s_rows;

void UI_HelpBegin(const char *title, unsigned top)
{
	s_top = top;
	s_rows = 0;
	ST7735S_FillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, COLOR_BG);
	UI_TitleBar(TR_KEYS, title);
}

void UI_HelpAdd(const char *text) { table(text, s_top, &s_rows); }

unsigned UI_HelpEnd(void)
{
	if (s_rows > UI_HELP_ROWS) {     /* where in the list this is */
		unsigned all = UI_HELP_ROWS * ROW_H, h = all * UI_HELP_ROWS / s_rows;

		ST7735S_FillRect(126, ROW_Y, 2, (uint8_t)all, COLOR_FAINT);
		ST7735S_FillRect(126, (uint8_t)(ROW_Y + all * s_top / s_rows), 2, (uint8_t)h, COLOR_ACCENT);
	}
#if UI_LANGUAGE == 9
	UI_PrintString12(s_rows > UI_HELP_ROWS ? TR_UP_DN_MORE_EXIT_BACK : TR_EXIT_BACK_2, 2, 116, COLOR_DIM, COLOR_BG);
#else
	UI_PrintString(s_rows > UI_HELP_ROWS ? TR_UP_DN_MORE_EXIT_BACK : TR_EXIT_BACK_2, 2, 118, COLOR_DIM, COLOR_BG, 1);
#endif
	return s_rows;
}
