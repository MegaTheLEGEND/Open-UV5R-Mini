/* Open-UV5R-Mini: TASK MANAGER. See app/taskman.h. Four pages, UP / DOWN:
 *   MEMORY    the system's variables, the buffers (FM radio, decoders), the apps' RAM, the stack (the most ever used)
 *             and Bluetooth's RAM
 *   STORAGE   the app slot's parts in flash: core, system, apps; the external flash
 *   RUNNING   CPU load and what is going on
 *   APPS      the app modules and their size; MENU opens one
 * A module of the main flash since 1.0.19 (app/tasksys.c has the system's part). */
#include "lang/lang.h"
#include "app/taskman.h"
#include "app/app.h"
#include "app/bcast.h"
#include "app/keys.h"
#include "bt/bt.h"
#include "driver/st7735s.h"
#include "module/loader.h"
#include "module/modules.h"
#include "module/shelf.h"
#include "radio/radio.h"
#include "radio/scan.h"
#include "store/settings.h"
#include "ui/helper.h"
#include "ui/status.h"
#include "ui/theme.h"

static uint8_t  s_page, s_sel;
static uint16_t s_ms;

static char *put(char *o, const char *s) { while (*s) *o++ = *s++; *o = 0; return o; }

static char *kb(char *o, uint32_t n)     /* "51K", "0.9K" */
{
	if (n < 10240u) {
		o = APPS_PutInt(o, (int)(n / 1024u));
		*o++ = '.';
		o = APPS_PutInt(o, (int)(n % 1024u * 10u / 1024u));
	} else
		o = APPS_PutInt(o, (int)(n / 1024u));
	return put(o, "K");
}

#if UI_LANGUAGE == 9
/* 12 px Han cells: the rows sit 12 px apart (the English page used 11, and 20 for the bars) and the
 * 12 px face carries the ASCII too, so a mixed line keeps one baseline. */
#define TM_LINE_Y(r)   ((uint8_t)(16u + 12u * (r)))
#define TM_BAR_STEP    19u
#define TM_BAR_HINT_Y  114u
#define TM_ERR_Y       94u

static void squeeze(char *d, const char *s)   /* the zh table kept the English page's column padding; at
                                               * 12 px the Han cells separate the fields by themselves */
{
	char *o = d;

	while (*s)
		if (*s == ' ') {
			if (o != d && o[-1] != ' ')
				*o++ = ' ';
			s++;
		} else
			*o++ = *s++;
	*o = 0;
}

static void line(int row, const char *s, uint16_t color)
{
	char d[24];

	squeeze(d, s);
	UI_PrintPadded(d, 2, TM_LINE_Y(row), color, COLOR_BG, 21);
}
#endif

/* a name, "used/of", a bar */
static void bar(int row, const char *name, uint32_t used, uint32_t of)
{
	char b[22], v[16], *o;
	uint8_t w = of ? (uint8_t)(used >= of ? 124u : used * 124u / of) : 0;
#if UI_LANGUAGE == 9
	uint8_t y = (uint8_t)(16u + TM_BAR_STEP * row);
#else
	uint8_t y = (uint8_t)(16 + 20 * row);
#endif
	unsigned n, k;

	o = kb(v, used);
	*o++ = '/';
	kb(o, of);
	for (n = 0; v[n]; n++)
		;
#if UI_LANGUAGE == 9
	/* name on the left, "used/of" right-aligned by columns (a Han character is two), bar 13 px down */
	UI_PrintPadded(name, 2, y, COLOR_TEXT, COLOR_BG, 12);
	UI_PrintString(v, (uint8_t)(124u - 6u * n), y, COLOR_TEXT, COLOR_BG, 1);
	if (w)
		ST7735S_FillRect(2, (uint8_t)(y + 13), w, 5, used * 10u >= of * 9u ? COLOR_WARN : COLOR_ACCENT);
	if (w < 124u)
		ST7735S_FillRect((uint8_t)(2 + w), (uint8_t)(y + 13), (uint8_t)(124 - w), 5, COLOR_FAINT);
#else
	for (k = 0; k < 21u; k++)
		b[k] = ' ';
	b[21] = 0;
	for (k = 0; name[k] && k < 12u; k++)
		b[k] = name[k];
	for (k = 0; k < n; k++)
		b[21u - n + k] = v[k];
	UI_PrintString(b, 2, y, COLOR_TEXT, COLOR_BG, 1);
	if (w)
		ST7735S_FillRect(2, (uint8_t)(y + 10), w, 5, used * 10u >= of * 9u ? COLOR_WARN : COLOR_ACCENT);
	if (w < 124u)
		ST7735S_FillRect((uint8_t)(2 + w), (uint8_t)(y + 10), (uint8_t)(124 - w), 5, COLOR_FAINT);
#endif
}

static uint32_t mods_ram(void)
{
	const ModHead_t *h;
	uint32_t n = MOD_RAM_SHARED;

	for (int i = 0; (h = MODULES_Head(i)) != 0; i++)
		if (!(h->flags & MOD_F_SHARED))
			n += h->bss_end - h->data_start;
	return n;
}

static uint32_t mods_flash(void)
{
	const ModHead_t *h;
	uint32_t n = 0;

	for (int i = 0; (h = MODULES_Head(i)) != 0; i++)
		n += h->units * MAP_UNIT;
	return n;
}

static int mods_count(void)
{
	ModRow_t m;
	int n = 0;

	while (MODULES_Row(n, &m))
		n++;
	return n;
}

#if UI_LANGUAGE != 9
static void line(int row, const char *s, uint16_t color)
{
	UI_PrintPadded(s, 2, (uint8_t)(16 + 11 * row), color, COLOR_BG, 21);
}
#endif

static void running(void)
{
	char b[24], *o;
	int r = 0;

	uint32_t v[TASKS_MEM_N];

	TASKS_Mem(v);
	o = APPS_PutInt(put(b, TR_CPU), (int)v[5]);
	put(o, "%");
	line(r++, b, COLOR_TEXT);
	o = put(b, TR_TICK);
	o = APPS_PutInt(o, gAppTickMs);
	put(o, TR_MS);
	line(r++, b, COLOR_TEXT);
	line(r++, RADIO_State() == RADIO_TX ? TR_RADIO_TRANSMIT : RADIO_State() == RADIO_RX_OPEN ? TR_RADIO_RECEIVING : TR_RADIO_LISTENING, COLOR_TEXT);
	line(r++, v[6] & 1u ? TR_DUAL_WATCH_ON : TR_DUAL_WATCH_OFF, v[6] & 1u ? COLOR_INFO : COLOR_DIM);
	line(r++, SCAN_Active() ? TR_SCAN_ON : TR_SCAN_OFF, SCAN_Active() ? COLOR_INFO : COLOR_DIM);
	if (v[6] & 8u)
		line(r++, v[6] & 4u ? TR_FM_RADIO_ON : TR_FM_RADIO_OFF, v[6] & 4u ? COLOR_INFO : COLOR_DIM);
	line(r++, BT_IsConnected() ? TR_BLUETOOTH_CONNECTED : BT_IsAvailable() ? TR_BLUETOOTH_READY : TR_BLUETOOTH_OFF, BT_IsConnected() ? COLOR_INFO : COLOR_DIM);
	line(r++, v[6] & 2u ? TR_VOX_ON_2 : TR_VOX_OFF_2, v[6] & 2u ? COLOR_INFO : COLOR_DIM);
}

static char *ver(char *o, const ModRow_t *h)   /* "1.0"; nothing for an app from before there were versions */
{
	if (h->ver) {
		o = APPS_PutInt(o, h->ver >> 8);
		*o++ = '.';
		o = APPS_PutInt(o, h->ver & 255);
	}
	return o;
}

static void apps(void)
{
	ModRow_t h;
	int top = s_sel > 7 ? s_sel - 7 : 0;

	for (int r = 0; r < 8; r++) {
#if UI_LANGUAGE != 9
		char b[24], *o;
#endif
		if (!MODULES_Row(top + r, &h)) {
			line(r, r == 0 ? TR_NO_APPS : "", COLOR_DIM);
			continue;
		}
#if UI_LANGUAGE == 9
		{                                /* name / version / size as three columns: a Han name would
		                                  * throw the byte-width padding of the English page off */
			char v[16];   /* "10.10 +999.9K" */
			char *p = ver(v, &h);
			uint16_t col = top + r == s_sel ? COLOR_WARN : COLOR_TEXT;

			*p++ = ' ';
			*p++ = h.shelf ? '+' : ' ';
			kb(p, h.size);
			{
				const char *nm = h.name;
#if UI_LANGUAGE == 9
				if (h.id == MOD_FMRADIO)   /* the built-in FM radio's name, Chinese with the pack */
					nm = TR_FM_RADIO;
#endif
				UI_PrintPadded(nm, 2, TM_LINE_Y(r), col, COLOR_BG, 10);
			}
			UI_PrintString(v, 66, TM_LINE_Y(r), col, COLOR_BG, 1);
		}
#else
		o = put(b, h.name);
		while (o < b + 13)
			*o++ = ' ';
		o = ver(o, &h);
		*o++ = ' ';
		while (o < b + 16)
			*o++ = ' ';
		*o++ = h.shelf ? '+' : ' ';      /* in the external flash */
		kb(o, h.size);
		line(r, b, top + r == s_sel ? COLOR_WARN : COLOR_TEXT);
#endif
	}
}

/* the four pages' titles: LANG_Word through the TR_ names, no table of words in the module */
static const char *title(uint8_t page)
{
	switch (page) {
	case 0:  return TR_MEMORY;
	case 1:  return TR_STORAGE;
	case 2:  return TR_RUNNING;
	default: return TR_APPS;
	}
}

static void draw(bool full)
{

	if (full) {
		ST7735S_FillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, COLOR_BG);
		UI_TitleBar(title(s_page), "");
#if UI_LANGUAGE == 9
		UI_PrintString(s_page == 3 ? TR_PAGE_MENU_OPEN : TR_PAGE_EXIT_BACK, 2, TM_BAR_HINT_Y, COLOR_DIM, COLOR_BG, 1);
#else
		UI_PrintString(s_page == 3 ? TR_PAGE_MENU_OPEN : TR_PAGE_EXIT_BACK, 2, 116, COLOR_DIM, COLOR_BG, 1);
#endif
	}
	if (s_page == 0) {
		uint32_t v[TASKS_MEM_N];
		TASKS_Mem(v);
		bar(0, TR_VARIABLES, v[0], 0xE000u);
		bar(1, TR_BUFFERS, v[1], 0x8900u);
		bar(2, TR_APPS, mods_ram(), MOD_RAM_END - MOD_RAM);
		bar(3, TR_STACK, v[3], v[4]);
		bar(4, TR_BLUETOOTH, v[2], 0x9000u);
	} else if (s_page == 1) {
		const SysHead_t *sys = (const SysHead_t *)(uintptr_t)MAP_SYSTEM;
		bar(0, TR_SYSTEM, sys->magic == SYS_MAGIC ? sys->end - MAP_SYSTEM : 0u, MAP_SYSTEM_LEN);
		bar(1, TR_APPS, mods_flash(), MAP_MODULES_END - MAP_MODULES);
		bar(2, TR_CORE, MAP_SYSTEM - MAP_CORE, MAP_SYSTEM - MAP_CORE);
		bar(3, TR_FREE, MAP_MODULES_END - MAP_MODULES - mods_flash() + MAP_SYSTEM_END - (sys->magic == SYS_MAGIC ? sys->end : MAP_SYSTEM),
		    MAP_MODULES_END - MAP_SYSTEM);
		if (gAppsFlashOk)
			bar(4, TR_EXTERNAL_APPS, (SHELF_SECTORS - SHELF_Free()) * MAP_SECTOR, SHELF_SECTORS * MAP_SECTOR);
#if UI_LANGUAGE == 9
		else
			UI_PrintPadded(TR_EXT_FLASH_MISSING, 2, TM_ERR_Y, COLOR_WARN, COLOR_BG, 21);
#else
		else
			UI_PrintPadded(TR_EXT_FLASH_MISSING, 2, 98, COLOR_WARN, COLOR_BG, 21);
#endif
	} else if (s_page == 2)
		running();
	else
		apps();
}

static void enter(void)
{
	s_page = s_sel = 0;
	s_ms = 0;
}

static void leave(void) {}


static AppsResult_t key(KEY_Code_t k)
{
	ModRow_t m;

	if (k == KEY_ACT_EXIT)
		return APPS_EXIT;
	if (k == KEY_EQUALS || k == KEY_STAR || k == KEY_HASH) {
		s_page = (uint8_t)((s_page + 1u) % 4u);
		draw(true);
	} else if (s_page == 3 && k == KEY_ACT_MENU && MODULES_Row(s_sel, &m)) {
		TASKS_Go(m.def);
		return APPS_EXIT;
	} else if (k == KEY_ACT_UP || k == KEY_ACT_DOWN) {
		if (s_page == 3) {
			int n = mods_count();
			if (n)
				s_sel = (uint8_t)((s_sel + n + (k == KEY_ACT_UP ? -1 : 1)) % n);
			draw(false);
		} else {
			s_page = (uint8_t)((s_page + (k == KEY_ACT_UP ? 3u : 1u)) % 4u);
			draw(true);
		}
	}
	return APPS_STAY;
}

static AppsResult_t tick(bool full)
{
	if ((s_ms = (uint16_t)(s_ms + APP_TICK_MS)) >= 500u || full) {
		s_ms = 0;
		draw(full);
	}
	return APPS_STAY;
}

const AppDef_t APP_TASKS = { "TASK MANAGER", enter, key, tick, leave, false, false,
	TR_E(TR_UP_DN_PAGE_OR_PICK_AN_APP_NE), 0 };
