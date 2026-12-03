/* FREQ COPY (fcopy/fcopy.c of UV-5R-Mini-Apps, the real file) with a made-up BK4819: finds a frequency and a tone, saves them, and
 * EXIT always leaves. Run by tests/fcopy_host.py. */
#include <stdio.h>
#include <string.h>
#include "app/apps.h"
extern const AppDef_t APP_USER;
#include "app/app.h"
#include "app/keys.h"
#include "driver/bk4819.h"
#include "driver/st7735s.h"
#include "radio/radio.h"
#include "store/channels.h"
#include "ui/status.h"

Vfo_t    gVfo = { .freq = 44600000u };
uint32_t gAppsUptimeMs;
uint16_t gAppTickMs = 10;
static uint32_t on_air, rd;              /* the other radio's frequency, 0 = none */
static bool uhf, mr;
static uint16_t tone_raw;                /* 0.1 Hz, 0 = none */
static uint32_t now_ms, css_at;          /* the tone scan needs 500 ms to hear it */
static bool not_a_code;                  /* it also gives a DCS word that is no code */
static uint32_t saved_f;
static uint16_t saved_t;
static int saved_ch, left, bad;

void BK4819_WriteRegister(uint8_t r, uint16_t v) { (void)r; (void)v; }
uint16_t BK4819_ReadRegister(uint8_t r)
{
	if (r == 0x0D) {
		rd++;
		return on_air && uhf == (on_air >= 30000000u) ? (uint16_t)(on_air >> 16) : 0x8000u;
	}
	if (r == 0x68)
		return (uint16_t)(tone_raw * 206489u / 100000u);
	return (uint16_t)(on_air + (rd & 1u ? 0 : 41u));   /* the counter wanders a little */
}
uint16_t RADIO_ProbeRssi(uint32_t f, uint16_t us) { (void)us; uhf = f >= 30000000u; return 0; }
void RADIO_ProbeBegin(void) {}
void RADIO_ProbeEnd(void) { left++; }
void RADIO_Beep(uint16_t hz, uint16_t ms) { (void)hz; (void)ms; }
void BK4819_CssScanStart(void) { css_at = now_ms; }
BK4819_Tone_t BK4819_CssScanRead(uint32_t *v)
{
	if (now_ms - css_at < 500u)
		return BK4819_TONE_OFF;
	*v = not_a_code ? 0 : tone_raw;
	if (not_a_code)
		return BK4819_TONE_DCS_N;
	return tone_raw ? BK4819_TONE_CTCSS : BK4819_TONE_OFF;
}
bool APP_ChannelMode(void) { return mr; }
int  APP_Channel(void) { return mr ? 4 : -1; }
bool APP_CopySave(uint32_t f, uint16_t t, int ch) { saved_f = f; saved_t = t; saved_ch = ch; return true; }
bool CHANNEL_Load(uint16_t n, Channel_t *c) { (void)c; return n < 10; }
uint8_t UI_PrintString(const char *s, uint8_t x, uint8_t y, uint16_t f, uint16_t b, uint8_t k)
{
	(void)y; (void)f; (void)b;
	if (x + 6 * k * (int)strlen(s) > 128) {
		printf("too wide: %s\n", s);
		bad++;
	}
	return 0;
}
void UI_TitleBar(const char *t, const char *r) { (void)t; (void)r; }
void ST7735S_FillRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint16_t c)
{
	(void)x; (void)y; (void)w; (void)h; (void)c;
}
char *UI_FormatDec(char *b, uint32_t v, uint8_t n)
{
	b[n] = 0;
	while (n--) {
		b[n] = (char)('0' + v % 10);
		v /= 10;
	}
	return b;
}
char *APPS_PutInt(char *b, int v) { return b + sprintf(b, "%d", v); }

static void run(unsigned ms)
{
	for (unsigned t = 0; t < ms; t += APP_TICK_MS)
		now_ms += APP_TICK_MS, APP_USER.tick(t == 0);
}
static void ck(const char *what, bool ok) { printf("%-50s %s\n", what, ok ? "ok" : "FAIL"); bad += !ok; }
static AppsResult_t k(KEY_Code_t c) { return APP_USER.key(c); }

int main(void)
{
	APP_USER.enter();
	run(500);
	ck("EXIT leaves while looking", k(KEY_ACT_EXIT) == APPS_EXIT);
	k(KEY_ACT_MENU);
	ck("MENU with nothing found saves nothing", !saved_f);
	run(17000);
	ck("EXIT leaves after SCAN FAIL", k(KEY_ACT_EXIT) == APPS_EXIT);

	on_air = 14652013u;                      /* VHF, while it starts on UHF: it must change over */
	tone_raw = 1001;
	k(KEY_STAR);
	run(6000);
	ck("EXIT leaves once found", k(KEY_ACT_EXIT) == APPS_EXIT);
	k(KEY_ACT_MENU);
	ck("EXIT steps back from SAVE?", k(KEY_ACT_EXIT) == APPS_STAY);
	k(KEY_ACT_MENU);
	k(KEY_ACT_MENU);
	ck("VFO: 146.52000, 100.0 Hz", saved_f == 14652000u && saved_t == 1000u && saved_ch == -1);
	ck("EXIT leaves after saving", k(KEY_ACT_EXIT) == APPS_EXIT);

	on_air = 46256210u;
	tone_raw = 0;
	saved_f = 0;
	mr = true;
	k(KEY_STAR);
	run(6000);
	k(KEY_ACT_MENU);                         /* the tone is still being looked for */
	k(KEY_1);
	k(KEY_5);
	ck("EXIT takes back a digit", k(KEY_ACT_EXIT) == APPS_STAY);
	k(KEY_2);
	k(KEY_3);
	k(KEY_ACT_UP);
	k(KEY_ACT_MENU);
	k(KEY_ACT_MENU);
	ck("channel 124: 462.56250, no tone", saved_f == 46256250u && !saved_t && saved_ch == 123);

	k(KEY_STAR);
	run(25000);
	ck("EXIT leaves with no tone found", k(KEY_ACT_EXIT) == APPS_EXIT);
	mr = false;
	tone_raw = 885;
	not_a_code = true;
	k(KEY_STAR);
	run(6000);
	k(KEY_ACT_MENU);
	k(KEY_ACT_MENU);
	ck("88.5 Hz with a DCS word that is no code", saved_t == 885u);
	APP_USER.leave();
	ck("the receiver is given back", left == 1);
	printf(bad ? "FAIL\n" : "fcopy_host: all passed\n");
	return bad != 0;
}
