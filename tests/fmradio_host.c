/* PC test of FM RADIO (the real src/app/fmradio.c): its presets, its keys and its screens, with a made-up receiver, external
 * flash and LCD. tests/fmradio_host.py builds and runs it; the pictures go to the folder it is given. */
#include <stdio.h>
#include <string.h>
#include "app/fmradio.c"
#include "ui/userfont.h"

static uint8_t flash[0x10000];
static bool flash_bad;
static unsigned puts_n, bad, tunes;
static uint32_t tuned, station;
static uint16_t set_khz10;
bool test_pins[128];
bool gAppsFlashOk = true;
uint16_t gAppTickMs = 10;
void (*gSystemIdle)(void);
static RdsInfo_t rds;

void EXTFLASH_Read(uint32_t a, uint8_t *b, uint32_t n)
{
	if (a + n <= sizeof flash) memcpy(b, flash + a, n);
	else memset(b, 255, n);
}
int STORE_Put(uint32_t a, const uint8_t r[CHANNEL_SIZE])
{
	if (flash_bad) return -1;
	if (a < STORE_PRESETS || a >= STORE_PRESETS + 3u * CHANNEL_SIZE || a % CHANNEL_SIZE) bad++;   /* only its own three */
	memcpy(flash + a, r, CHANNEL_SIZE);
	puts_n++;
	return 0;
}
unsigned THEME_FontGet(void) { return 0; }
unsigned THEME_SysFontGet(void) { return 0; }

static uint16_t fb[LCD_HEIGHT][LCD_WIDTH];
static unsigned wx, wy, ww, wh, wpos, drawn;
void ST7735S_SetWindow(uint8_t x, uint8_t y, uint8_t w, uint8_t h)
{
	if (!w || !h || x + w > LCD_WIDTH || y + h > LCD_HEIGHT) { bad++; printf("off screen: %u,%u %ux%u\n", x, y, w, h); }
	wx = x; wy = y; ww = w; wh = h; wpos = 0;
}
void ST7735S_PushPixel(uint16_t c)
{
	unsigned x = wx + wpos % ww, y = wy + wpos / ww;
	if (wpos++ >= ww * wh || x >= LCD_WIDTH || y >= LCD_HEIGHT) bad++;
	else fb[y][x] = c;
	drawn++;
}
void ST7735S_End(void) { if (wpos != ww * wh) { bad++; printf("window %u,%u %ux%u: %u pixels\n", wx, wy, ww, wh, wpos); } }
void ST7735S_FillRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint16_t c)
{
	ST7735S_SetWindow(x, y, w, h);
	for (unsigned n = (unsigned)w * h; n; n--) ST7735S_PushPixel(c);
}

char    *APPS_PutInt(char *b, int v) { return b + sprintf(b, "%d", v); }
uint32_t APP_FmKhz(void) { return set_khz10 * 10u; }
uint8_t  APP_FmVolume(void) { return 10; }
void     APP_SetFm(uint32_t khz, uint8_t vol) { set_khz10 = (uint16_t)(khz / 10u); (void)vol; }
void     BCAST_ClockCheck(void) {}
static bool diag_on;
void     FMDIAG_Last(char d[3][22]) { (void)d; }
void     FMDIAG_Live(char d[3][22])
{
	if (!diag_on) return;
	strcpy(d[0], "S9 CK0200/01C2 H10272");
	strcpy(d[1], "IRQ/S 1172 PK 9311");
	strcpy(d[2], "OUT/S 48000 DR 0 A0");
}
bool     FMDIAG_Open(uint32_t khz, uint32_t mode) { (void)mode; tuned = khz; return true; }
void     FMRX_Close(void) {}
bool     FMRX_BeepPrepare(void) { return true; }
void     FMRX_SetVolume(uint8_t v) { (void)v; }
bool     FMRX_Tune(uint32_t khz) { tuned = khz; tunes++; memset(&rds, 0, sizeof rds); memset(rds.ps, ' ', 8); memset(rds.rt, ' ', 64); return true; }
bool     FMRX_Seek(uint32_t khz, uint32_t o) { (void)o; tuned = khz; return khz == station; }
int      FMRX_Rssi(void) { return -42; }
bool     FMRX_Stereo(void) { return true; }
bool     FMRX_TooFast(void) { return false; }
void     FMRX_ToneFill(void) {}
void     RADIO_ProbeBegin(void) {}
void     RADIO_ProbeEnd(void) {}
void     SYSTEM_SetTicksPerSec(uint32_t t) { (void)t; }
static bool rds_new;
bool     RDS_Poll(void) { bool n = rds_new; rds_new = false; return n; }
const RdsInfo_t *RDS_Info(void) { return &rds; }
const char *RDS_PtyName(uint8_t p) { (void)p; return "COUNTRY"; }
void     RDS_CallSign(uint16_t pi, char out[5]) { strcpy(out, pi ? "WOPN" : ""); }

static const char *dir;
static void dump(const char *name)
{
	char path[600];
	snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
	FILE *f = fopen(path, "wb");
	fprintf(f, "P6\n%d %d\n255\n", LCD_WIDTH, LCD_HEIGHT);
	for (int y = 0; y < LCD_HEIGHT; y++)
		for (int x = 0; x < LCD_WIDTH; x++) {
			uint16_t c = fb[y][x];
			unsigned char px[3] = { (unsigned char)((c >> 11) << 3), (unsigned char)(((c >> 5) & 63) << 2), (unsigned char)((c & 31) << 3) };
			fwrite(px, 1, 3, f);
		}
	fclose(f);
}

/* what the parts drew is what a whole redraw gives: nothing left over from the screen before */
static void same_as_full(const char *when)
{
	static uint16_t keep[LCD_HEIGHT][LCD_WIDTH];
	memcpy(keep, fb, sizeof fb);
	draw(true);
	if (memcmp(keep, fb, sizeof fb)) { bad++; printf("FAIL: left over after %s\n", when); }
}
static int fails;
static void check(bool ok, const char *what) { if (!ok) { fails++; printf("FAIL: %s\n", what); } }
static void ticks(unsigned ms) { for (; ms; ms -= 10u) APP_FM.tick(false); }
static AppsResult_t press(KEY_Code_t k) { AppsResult_t r = APP_FM.key(k); ticks(50); return r; }
static const KEY_Code_t DIG[10] = { KEY_0, KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_6, KEY_7, KEY_8, KEY_9 };
static void type(const char *t) { while (*t) press(DIG[*t++ - '0']); }
static void name(const char *ps, const char *rt)
{
	rds.pi = 0x7B33;
	memcpy(rds.ps, ps, 8);
	memset(rds.rt, ' ', 64);
	memcpy(rds.rt, rt, strlen(rt));
	rds_new = true;
	ticks(20);
}
static void open(void) { APP_FM.enter(); ticks(1100); }

int main(int argc, char **argv)
{
	dir = argc > 1 ? argv[1] : ".";
	memset(flash, 0xFF, sizeof flash);
	memset(rds.ps, ' ', 8);
	memset(rds.rt, ' ', 64);
	set_khz10 = 10110;
	gUiStatus.battery = 3;

	open();
	check(tuned == 101100u, "starts where it was");
	for (unsigned i = 0; i < PRESETS; i++) check(!pre_khz(i), "blank flash: no presets");
	press(KEY_ACT_VM);
	check(tuned == 101100u && !strcmp(s_f.bottom, "NO PRESETS YET"), "V/M without presets says so");
	same_as_full("the first screen");

	/* saved with its name */
	name("WOPN    ", "NOW PLAYING: SOME SONG BY SOMEONE");
	press(KEY_ACT_MENU);
	check(s_view == V_LIST && s_sel == 0, "MENU opens the list on the first free one");
	press(KEY_ACT_MENU);
	check(pre_khz(0) == 101100u && !memcmp(s_pre[0].name, "WOPN    ", 8) && puts_n == 1, "MENU on an empty row saves, one write");
	same_as_full("saving in the list");
	check(press(KEY_ACT_EXIT) == APPS_STAY && s_view == V_MAIN, "EXIT: back to the station");

	/* saved before its name came: it comes later, once it has stood still */
	type("885");
	check(tuned == 88500u, "typed 88.5");
	press(KEY_ACT_MENU);
	check(s_sel == 1, "on the next free row");
	press(KEY_EQUALS);
	press(KEY_ACT_EXIT);
	check(pre_khz(1) == 88500u && puts_n == 2, "= saves");
	name("CITY    ", "");
	ticks(1100);
	name("CITY 885", "");
	check(puts_n == 2, "a name that still changes is not written");
	ticks(6000);
	check(puts_n == 3 && !memcmp(s_pre[1].name, "CITY 885", 8), "the late name, written once");
	ticks(6000);
	check(puts_n == 3, "and not again");

	/* playing them */
	press(KEY_ACT_VM);
	check(tuned == 101100u, "V/M: from 2 round to 1");
	press(KEY_ACT_VM);
	check(tuned == 88500u, "V/M: 2");
	press(KEY_ACT_UP);
	check(tuned == 88600u, "UP: 100 kHz");
	press(KEY_ACT_VM);
	check(tuned == 101100u, "V/M off a preset: the first");
	press(KEY_ACT_MENU);
	press(KEY_2);
	check(tuned == 88500u && s_view == V_MAIN, "a digit in the list plays that one");
	same_as_full("a preset from the list");
	press(KEY_ACT_MENU);
	check(s_sel == 1, "the list opens on the one playing");
	press(KEY_ACT_UP);
	same_as_full("the bar moved up");
	press(KEY_ACT_UP);
	check(s_sel == 8, "UP from the first: the last");
	press(KEY_ACT_DOWN);
	same_as_full("the bar round the end");
	press(KEY_ACT_MENU);
	check(tuned == 101100u && s_view == V_MAIN, "MENU plays the row");
	{
		unsigned n = tunes;
		press(KEY_ACT_MENU);
		press(KEY_7);
		check(tunes == n && s_view == V_LIST && s_sel == 6, "a digit of an empty one only goes there");
	}

	/* deleting asks */
	press(KEY_ACT_DOWN); press(KEY_ACT_DOWN); press(KEY_ACT_DOWN);
	check(s_sel == 0, "on 1");
	press(KEY_0);
	check(pre_khz(0) == 101100u, "0 once: still there");
	press(KEY_ACT_DOWN);
	press(KEY_0);
	check(pre_khz(0) && pre_khz(1), "0 on another row starts again");
	press(KEY_0);
	check(!pre_khz(1) && pre_khz(0), "0 twice: gone");
	same_as_full("deleting");
	flash_bad = true;
	press(KEY_EQUALS);
	check(!pre_khz(1) && s_f.bottom_warn, "the flash refuses: said, and not kept");
	flash_bad = false;
	press(KEY_ACT_EXIT);

	/* the pictures, and all nine */
	static const struct { const char *t, *n; } S[PRESETS] = { { "889", "CLASSIC " }, { "921", "" }, { "945", "ROCK 945" }, { "973", "NEWS    " },
		{ "1011", "WOPN    " }, { "1035", "CITY FM " }, { "1067", "JAZZ    " } };
	for (unsigned i = 0; i < 7; i++) {
		type(S[i].t);
		if (*S[i].n) name(S[i].n, "");
		press(KEY_ACT_MENU);
		s_sel = (uint8_t)i;
		press(KEY_EQUALS);
		press(KEY_ACT_EXIT);
	}
	press(KEY_ACT_MENU);
	press(KEY_5);
	name("WOPN    ", "NOW PLAYING: SOME SONG BY SOMEONE");
	ticks(2300);
	s_rt_off = 0; rt_window();
	draw(true);
	dump("app_fm_rds");
	press(KEY_ACT_MENU);
	ticks(2300);
	dump("app_fm_presets");
	press(KEY_ACT_EXIT);
	type("66");
	dump("app_fm_typing");
	press(KEY_ACT_MENU);
	check(tuned == 66000u, "MENU ends a typed frequency, not the list");
	ticks(1000);
	name("AB      ", "SHORT");
	same_as_full("the low band");
	dump("app_fm_low");
	press(KEY_ACT_AB);
	check(s_view == V_RDS, "A/B: the RDS page");
	check(press(KEY_ACT_EXIT) == APPS_STAY && s_view == V_MAIN, "EXIT from it: the station");
	same_as_full("the RDS page");

	/* seek still works, and a quiet screen draws little */
	station = 66300u;
	press(KEY_EQUALS);
	ticks(100);
	check(tuned == 66300u && !s_seek, "seek stops on the station");
	ticks(2500);
	drawn = 0;
	ticks(3000);
	check(drawn == 0, "nothing changes, nothing is drawn");
	if (drawn) printf("  %u pixels in 3 s\n", drawn);

	/* after a restart */
	check(press(KEY_ACT_EXIT) == APPS_EXIT, "EXIT leaves");
	APP_FM.leave();
	memset(s_pre, 0, sizeof s_pre);
	open();
	check(tuned == 66300u && pre_khz(4) == 101100u && !memcmp(s_pre[4].name, "WOPN    ", 8) && !pre_khz(7), "the presets are kept");
	flash[STORE_PRESETS + 5] ^= 1;           /* a damaged record: its three are empty, the rest stay */
	APP_FM.leave();
	open();
	check(!pre_khz(0) && !pre_khz(2) && pre_khz(3) == 97300u, "a damaged record is not used");
	diag_on = true;
	ticks(1100);
	dump("app_fm");
	same_as_full("the readouts");
	check(!bad, "drawing or flash out of bounds");
	printf("fmradio_host: %s\n", fails || bad ? "FAILED" : "all passed");
	return fails || bad;
}
