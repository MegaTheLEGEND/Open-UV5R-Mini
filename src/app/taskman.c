/* Open-UV5R-Mini: TASK MANAGER. See app/taskman.h. Four pages, UP / DOWN:
 *   MEMORY    the system's variables, the buffers (FM radio, decoders), the apps' RAM, the stack (the most ever used)
 *             and Bluetooth's RAM
 *   STORAGE   the app slot's parts in flash: core, system, apps; the external flash
 *   RUNNING   CPU load and what is going on
 *   APPS      the app modules and their size; MENU opens one */
#include "app/taskman.h"
#include "app/app.h"
#include "app/bcast.h"
#include "app/keys.h"
#include "bt/bt.h"
#include "driver/st7735s.h"
#include "module/loader.h"
#include "module/shelf.h"
#include "radio/radio.h"
#include "radio/scan.h"
#include "store/settings.h"
#include "ui/helper.h"
#include "ui/status.h"
#include "ui/theme.h"

uint8_t gCpuLoad;

#define STACK_TOP 0xD910u                /* start.S */
#define STACK_LOW 0xC000u                /* Bluetooth's RAM is below (firmware.ld) */
#define PAINT     0x5AC35AC3u

static uint8_t  s_page, s_sel;
static uint16_t s_ms;

#ifdef SPLIT_IMAGE
extern char __data_start[], __bss_end[], __ram2_end[], __btram_bss_end[], __btram_heap_start[], __btram_heap_end[];
#define SPAN(a, b) ((uint32_t)((uintptr_t)(b) - (uintptr_t)(a)))
#define USED_RAM   SPAN(__data_start, __bss_end)
#define USED_RAM2  SPAN(0x22000u, __ram2_end)
#define USED_BT    SPAN(0x3000u, __btram_bss_end)

void TASKS_PaintStack(void)
{
	uint32_t here;

	for (volatile uint32_t *p = (volatile uint32_t *)STACK_LOW; (uintptr_t)p < (uintptr_t)&here - 256u; p++)
		*p = PAINT;
}

static uint32_t stack_used(void)
{
	const uint32_t *p = (const uint32_t *)STACK_LOW;

	while ((uintptr_t)p < STACK_TOP && *p == PAINT)
		p++;
	return STACK_TOP - (uint32_t)(uintptr_t)p;
}
#else
#define USED_RAM  0u
#define USED_RAM2 0u
#define USED_BT   0u
void TASKS_PaintStack(void) {}
static uint32_t stack_used(void) { return 0; }
#endif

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

/* a name, "used/of", a bar */
static void bar(int row, const char *name, uint32_t used, uint32_t of)
{
	char b[22], v[16], *o;
	uint8_t y = (uint8_t)(16 + 20 * row), w = of ? (uint8_t)(used >= of ? 124u : used * 124u / of) : 0;
	unsigned n, k;

	o = kb(v, used);
	*o++ = '/';
	kb(o, of);
	for (n = 0; v[n]; n++)
		;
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

static void line(int row, const char *s, uint16_t color)
{
	UI_PrintPadded(s, 2, (uint8_t)(16 + 11 * row), color, COLOR_BG, 21);
}

static void running(void)
{
	char b[24], *o;
	int r = 0;

	o = APPS_PutInt(put(b, "CPU       "), gCpuLoad);
	put(o, "%");
	line(r++, b, COLOR_TEXT);
	o = put(b, "TICK      ");
	o = APPS_PutInt(o, gAppTickMs);
	put(o, " MS");
	line(r++, b, COLOR_TEXT);
	line(r++, RADIO_State() == RADIO_TX ? "RADIO     TRANSMIT" : RADIO_State() == RADIO_RX_OPEN ? "RADIO     RECEIVING" : "RADIO     LISTENING", COLOR_TEXT);
	line(r++, gStock.raw[SET_DUAL_WATCH] ? "DUAL WATCH ON" : "DUAL WATCH OFF", gStock.raw[SET_DUAL_WATCH] ? COLOR_INFO : COLOR_DIM);
	line(r++, SCAN_Active() ? "SCAN      ON" : "SCAN      OFF", SCAN_Active() ? COLOR_INFO : COLOR_DIM);
#if APP_FM_ENABLE
	line(r++, BCAST_On() ? "FM RADIO  ON" : "FM RADIO  OFF", BCAST_On() ? COLOR_INFO : COLOR_DIM);
#endif
	line(r++, BT_IsConnected() ? "BLUETOOTH CONNECTED" : BT_IsAvailable() ? "BLUETOOTH READY" : "BLUETOOTH OFF", BT_IsConnected() ? COLOR_INFO : COLOR_DIM);
	line(r++, gStock.raw[0x3A] == 1u ? "VOX       ON" : "VOX       OFF", gStock.raw[0x3A] == 1u ? COLOR_INFO : COLOR_DIM);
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
		char b[24], *o;
		if (!MODULES_Row(top + r, &h)) {
			line(r, r == 0 ? "NO APPS" : "", COLOR_DIM);
			continue;
		}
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
	}
}

static void draw(bool full)
{
	static const char *const TITLE[] = { "MEMORY", "STORAGE", "RUNNING", "APPS" };

	if (full) {
		ST7735S_FillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, COLOR_BG);
		UI_TitleBar(TITLE[s_page], "");
		UI_PrintString(s_page == 3 ? "= PAGE   MENU OPEN" : "= PAGE   EXIT BACK", 2, 118, COLOR_DIM, COLOR_BG, 1);
	}
	if (s_page == 0) {
		bar(0, "VARIABLES", USED_RAM, 0xE000u);
		bar(1, "BUFFERS", USED_RAM2, 0x8900u);
		bar(2, "APPS", mods_ram(), MOD_RAM_END - MOD_RAM);
		bar(3, "STACK", stack_used(), STACK_TOP - STACK_LOW);
		bar(4, "BLUETOOTH", USED_BT, 0x9000u);
	} else if (s_page == 1) {
		const SysHead_t *sys = (const SysHead_t *)(uintptr_t)MAP_SYSTEM;
		bar(0, "SYSTEM", sys->magic == SYS_MAGIC ? sys->end - MAP_SYSTEM : 0u, MAP_SYSTEM_LEN);
		bar(1, "APPS", mods_flash(), MAP_MODULES_END - MAP_MODULES);
		bar(2, "CORE", MAP_SYSTEM - MAP_CORE, MAP_SYSTEM - MAP_CORE);
		bar(3, "FREE", MAP_MODULES_END - MAP_MODULES - mods_flash() + MAP_SYSTEM_END - (sys->magic == SYS_MAGIC ? sys->end : MAP_SYSTEM),
		    MAP_MODULES_END - MAP_SYSTEM);
		if (gAppsFlashOk)
			bar(4, "EXTERNAL APPS", (SHELF_SECTORS - SHELF_Free()) * MAP_SECTOR, SHELF_SECTORS * MAP_SECTOR);
		else
			UI_PrintPadded("EXT FLASH MISSING", 2, 98, COLOR_WARN, COLOR_BG, 21);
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

static const AppDef_t *s_go;
const AppDef_t *TASKS_Chosen(void) { const AppDef_t *a = s_go; s_go = 0; return a; }

static AppsResult_t key(KEY_Code_t k)
{
	ModRow_t m;

	if (k == KEY_ACT_EXIT)
		return APPS_EXIT;
	if (k == KEY_EQUALS || k == KEY_STAR || k == KEY_HASH) {
		s_page = (uint8_t)((s_page + 1u) % 4u);
		draw(true);
	} else if (s_page == 3 && k == KEY_ACT_MENU && MODULES_Row(s_sel, &m)) {
		s_go = m.def;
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
	"UP/DN   PAGE, OR PICK\n        AN APP\n=       NEXT PAGE\nMENU    OPEN THE APP\nEXIT    LEAVE", 0 };
