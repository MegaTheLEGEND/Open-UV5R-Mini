/* Open-UV5R-Mini: HEARD (ENABLE_APP_HEARD): the last receptions, newest first: side, channel or frequency, how long,
 * how long ago (app.c keeps the list; lost at power-off, as there is no clock). MENU tunes to one, 0 clears the list.
 *
 * Keys: UP / DOWN choose, MENU tune there, 0 clear, EXIT back. */
#include "lang/lang.h"
#include "app/apps.h"
#if APP_HEARD_ENABLE
#include "app/app.h"
#include "app/keys.h"
#include "driver/st7735s.h"
#include "ui/helper.h"
#if UI_LANGUAGE == 9
#include "ui/screen_apps.h"
#endif
#include "ui/status.h"
#include "ui/theme.h"

static uint8_t  s_sel, s_top;           /* the chosen one, and the first on the screen */
#if UI_LANGUAGE == 9
#define ROWS UI_HEARD_ROWS
#else
#define ROWS HEARD_MAX
#endif
static uint16_t s_ms;

static void span(char **o, uint32_t s)   /* "45S", "12M", "3H" */
{
	*o = APPS_PutInt(*o, (int)(s < 100u ? s : s < 6000u ? s / 60u : s / 3600u));
	*(*o)++ = s < 100u ? 'S' : s < 6000u ? 'M' : 'H';
}

#if UI_LANGUAGE == 9
static UiHeard_t s_h;
#endif

#if UI_LANGUAGE == 9
static void draw(bool full)
{
	Reception_t h;

	/* newest first: "A CH-005  12S   3M AGO" (21 columns at most, the core draws it at 12 px);
	 * the window follows s_top, as the list holds more than one screen */
	for (int row = 0; row < UI_HEARD_ROWS; row++) {
		int i = s_top + row;
		char *o = s_h.row[row];

		if (!APP_Heard(i, &h)) {
			*o = 0;
			continue;
		}
		*o++ = h.side ? 'B' : 'A';
		*o++ = ' ';
		if (h.ch >= 0) {
			*o++ = 'C';
			*o++ = 'H';
			*o++ = '-';
			UI_FormatDec(o, (uint32_t)h.ch + 1u, 3);
			o += 3;
		} else
			o = APPS_FormatMhz(o, h.freq);
		*o++ = ' ';
		span(&o, h.len_ms / 1000u);
		while (o < s_h.row[i] + 14)
			*o++ = ' ';
		span(&o, (gAppsUptimeMs - h.end) / 1000u);
		*o = 0;
	}
	s_h.sel = s_sel;
	s_h.top = s_top;
	UI_HeardDraw(&s_h, full);
}
#else
static void draw(bool full)
{
	char b[22], *o;
	Reception_t h;

	if (full) {
		ST7735S_FillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, COLOR_BG);
		UI_TitleBar(TR_HEARD, "");
		UI_PrintString(TR_MENU_TUNE_0_CLEAR, 2, 118, COLOR_DIM, COLOR_BG, 1);
	}
	for (int row = 0; row < ROWS; row++) {
		int i = s_top + row;
		uint8_t y = (uint8_t)(15 + 12 * row);
		if (!APP_Heard(i, &h)) {
			UI_PrintPadded(i ? "" : TR_NOBODY_YET, 2, y, COLOR_DIM, COLOR_BG, 21);
			continue;
		}
		/* "A 462.563 12S   3M AGO"; channels "A CH-005" */
		o = b;
		*o++ = !h.len_ms ? ' ' : h.side ? 'B' : 'A';   /* the older ones: when, not where or how long */
		*o++ = ' ';
		if (h.ch >= 0) {
			*o++ = 'C';
			*o++ = 'H';
			*o++ = '-';
			UI_FormatDec(o, (uint32_t)h.ch + 1u, 3);
			o += 3;
		} else
			o = APPS_FormatMhz(o, h.freq);
		*o++ = ' ';
		if (h.len_ms)
			span(&o, h.len_ms / 1000u);
		while (o < b + 14)
			*o++ = ' ';
		span(&o, (gAppsUptimeMs - h.end) / 1000u);
		*o = 0;
		UI_PrintPadded(b, 2, y, i == s_sel ? COLOR_WARN : COLOR_TEXT, COLOR_BG, 21);
	}
	UI_PrintPadded(TR_WHERE_HOW_LONG_AGO, 2, 106, COLOR_DIM, COLOR_BG, 21);
}
#endif

static void enter(void)
{
	s_sel = s_top = 0;
	s_ms = 0;
}

static void leave(void) {}

static AppsResult_t key(KEY_Code_t k)
{
	Reception_t h;

	if (k == KEY_ACT_EXIT)
		return APPS_EXIT;
	if (k == KEY_ACT_DOWN && APP_Heard(s_sel + 1, &h))
		s_sel++;
	else if (k == KEY_ACT_UP && s_sel)
		s_sel--;
	else if (k == KEY_0) {
		APP_HeardClear();
		s_sel = 0;
	} else if (k == KEY_ACT_MENU && APP_Heard(s_sel, &h)) {
		if (h.ch >= 0) {
			gAppsChannel = h.ch;
			return APPS_CHANNEL;
		}
		gAppsTune = h.freq;
		return APPS_TUNE;
	}
	if (s_sel < s_top)
		s_top = s_sel;
	else if (s_sel >= s_top + ROWS)
		s_top = (uint8_t)(s_sel - ROWS + 1u);
	draw(false);
	return APPS_STAY;
}

static AppsResult_t tick(bool full)
{
	if ((s_ms = (uint16_t)(s_ms + APP_TICK_MS)) >= 1000u || full) {
		s_ms = 0;
		draw(full);
	}
	return APPS_STAY;
}

const AppDef_t APP_HEARD = { "HEARD", enter, key, tick, leave, false, false,
	TR_E(TR_WHO_WAS_HEARD_NEWEST_FIRST_H) TR_E(TR_0_CLEAR_EXIT_LEAVE), 0 };
#endif
