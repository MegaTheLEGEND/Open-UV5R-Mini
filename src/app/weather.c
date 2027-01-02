/* Open-UV5R-Mini: WEATHER (ENABLE_APP_WEATHER): the seven weather radio channels of the US (NOAA) and Canada, receive
 * only. Opens on the strongest one; the receiver is held by RADIO_Probe*. The 1050 Hz alert tone is not listened for.
 *
 * Squelch, as in MARINE: the radio's own setting (the selected side's, 0 to 9; 0 is always open). RADIO_Apply() is run
 * once at 162 MHz so the system works out its thresholds, calibration included; the chip's squelch result (REG_0C bit 1)
 * then decides, and the app only mutes the chip's audio (REG_47).
 *
 * Keys: 1-7 a channel, UP / DOWN the next one, * the strongest again, = held 1 s the monitor (squelch open until it is
 * let go), EXIT back. PTT leaves and transmits on the selected side as ever. */
#include "lang/lang.h"
#include "app/apps.h"
#if APP_WEATHER_ENABLE
#include "app/app.h"
#include "app/input.h"
#include "app/keys.h"
#include "app/light.h"
#include "driver/bk4819.h"
#include "driver/st7735s.h"
#include "driver/system.h"
#include "radio/radio.h"
#include "ui/helper.h"
#include "ui/screen_main.h"
#include "ui/status.h"
#include "ui/theme.h"

#define NCH 7
static const uint32_t FREQ[NCH] = { 16255000u, 16240000u, 16247500u, 16242500u, 16245000u, 16250000u, 16252500u };

static uint8_t  s_ch;
static uint16_t s_level, s_ms;

#define SQ_SETTLE_MS 40u                 /* after tuning: the chip's answer is not believed yet */
#define SQ_HANG_MS   100u                /* closed this long before the audio is muted */
#define EQ_HOLD_MS   1000u               /* = down this long: monitor */

static uint8_t  s_sq;                    /* the radio's squelch level the chip is set to */
static uint16_t s_thr, s_af;             /* REG_78 as the system set it, REG_47 with the audio on */
static uint32_t s_tuned, s_heard, s_eq_at;   /* gAppsUptimeMs: when tuned, when a signal was last there, when = went down */
static bool     s_open, s_eq, s_mon;     /* audio on; = is down; held long enough, monitoring */
static const LightFeature_t *s_light;
static const InputFeature_t *s_in;

static void draw(bool full)
{
	char b[22], *o;
	int bars;

	if (full) {
		ST7735S_FillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, COLOR_BG);
		UI_TitleBar(TR_WEATHER, TR_RX_ONLY);
		UI_PrintString(TR_1_7_UP_DN_CHANNEL, 2, 104, COLOR_DIM, COLOR_BG, 1);
		UI_PrintString(TR_STRONGEST_EXIT, 2, 116, COLOR_DIM, COLOR_BG, 1);
	}
	b[0] = 'W';
	b[1] = 'X';
	b[2] = (char)('1' + s_ch);
	b[3] = 0;
	UI_PrintString(b, 46, 20, COLOR_ACCENT, COLOR_BG, 2);
	UI_FormatFreq(b, FREQ[s_ch]);
	UI_PrintString(b, 10, 44, COLOR_TEXT, COLOR_BG, 2);
	o = APPS_PutInt(b, (int)s_level / 2 - 160);
	for (const char *p = " DBM"; (*o++ = *p++) != 0; )
		;
	UI_PrintPadded(b, 2, 70, COLOR_DIM, COLOR_BG, 13);
	UI_PrintString("SQ", 92, 70, COLOR_DIM, COLOR_BG, 1);
	APPS_PutInt(b, s_sq);
	UI_PrintString(b, 110, 70, COLOR_DIM, COLOR_BG, 1);
	bars = ((int)s_level / 2 - 160 + 130) * 124 / 90;
	bars = bars < 0 ? 0 : bars > 124 ? 124 : bars;
	if (bars)
		ST7735S_FillRect(2, 82, (uint8_t)bars, 8, s_open ? COLOR_RX : COLOR_DIM);
	if (bars < 124)
		ST7735S_FillRect((uint8_t)(2 + bars), 82, (uint8_t)(124 - bars), 8, COLOR_FAINT);
	{
		char m[16], *p = m;
		for (const char *q = "= "; *q; )
			*p++ = *q++;
		for (const char *q = TR_MONITOR; *q && p < m + sizeof m - 1u; )
			*p++ = *q++;
		*p = 0;
		UI_PrintString(m, 2, 93, s_mon ? COLOR_RX : COLOR_DIM, COLOR_BG, 1);
	}
}

/* the audio and the green LED where s_open says */
static void apply(void)
{
	BK4819_WriteRegister(0x47, s_open ? s_af : (uint16_t)(s_af & ~0x0F00u));   /* bits 8-11: the source, 0 = mute */
	if (s_light)
		s_light->led(false, s_open);
}

static void tune(int ch)
{
	uint8_t mod = gVfo.mod;

	s_ch = (uint8_t)((ch + NCH) % NCH);
	gVfo.mod = MOD_FM;                   /* a selected side on AM would be heard as AM here */
	RADIO_ProbeListen(FREQ[s_ch]);
	gVfo.mod = mod;
	s_af = BK4819_ReadRegister(0x47);
	s_tuned = s_heard = gAppsUptimeMs;
	s_open = !s_sq || s_mon;             /* muted until the chip says there is a signal */
	apply();
	BK4819_WriteRegister(0x78, s_thr);
	s_level = RADIO_ProbeLevel();
}

/* The receiver, and the system's thresholds for these channels: gVfo is borrowed for one RADIO_Apply() and put back.
 * That comes before ProbeBegin, which sets the chip to FM again whatever the side is on. With squelch 0 it also leaves
 * the radio "receiving", which would keep the screen lit. */
static void begin(void)
{
	uint32_t f = gVfo.freq;

	RADIO_ProbeEnd();
	gVfo.freq = 16255000u;
	RADIO_Apply();
	gVfo.freq = f;
	s_thr = BK4819_ReadRegister(0x78);
	s_sq = gVfo.squelch;
	RADIO_ProbeBegin();
}

static void squelch_tick(void)
{
	uint32_t now = gAppsUptimeMs;

	if (s_eq) {
		s_eq = (s_in->down() & INPUT_BIT(KEY_EQUALS)) != 0;
		if (s_eq)
			s_mon = now - s_eq_at >= EQ_HOLD_MS;
		else if (s_mon)
			s_mon = s_open = false;      /* the squelch decides again, at once */
	}
	if (!s_sq || s_mon)
		s_open = true;
	else if (now - s_tuned >= SQ_SETTLE_MS) {
		if (BK4819_ReadRegister(0x0C) & 0x0002u) {
			s_open = true;
			s_heard = now;
		} else if (now - s_heard >= SQ_HANG_MS)
			s_open = false;
	}
}

/* Each channel read three times, 40 ms to settle the first time (the front end and the AGC change), summed: one
 * read 20 ms after a hop often picked a channel of noise (1.0.20). */
static void strongest(void)
{
	uint16_t sum[NCH] = { 0 };
	int ch = 0;

	RADIO_ProbeListen(0);
	(void)RADIO_ProbeRssi(FREQ[0], 20000);           /* the VHF front end on before the first counts */
	for (int round = 0; round < 3; round++)
		for (int i = 0; i < NCH; i++) {
			SYSTEM_WatchdogClear();
			sum[i] = (uint16_t)(sum[i] + RADIO_ProbeRssi(FREQ[i], round ? 15000 : 40000));
		}
	for (int i = 1; i < NCH; i++)
		if (sum[i] > sum[ch])
			ch = i;
	tune(ch);
}

static void enter(void)
{
	s_light = (const LightFeature_t *)SYS_Feature(SYS_FEATURE_LIGHT, 1);
	s_in = (const InputFeature_t *)SYS_Feature(SYS_FEATURE_INPUT, INPUT_FEATURE_REV);
	begin();
	s_ms = 0;
	s_eq = s_mon = false;
	strongest();
}

static void leave(void)
{
	RADIO_ProbeListen(0);
	RADIO_ProbeEnd();
}

static AppsResult_t key(KEY_Code_t k)
{
	int d = KEY_Digit(k);

	s_eq = s_mon = false;                /* another key ends the monitor */
	if (k == KEY_ACT_EXIT)
		return APPS_EXIT;
	if (d >= 1 && d <= NCH)
		tune(d - 1);
	else if (k == KEY_ACT_UP)
		tune(s_ch + 1);
	else if (k == KEY_ACT_DOWN)
		tune(s_ch - 1);
	else if (k == KEY_STAR)
		strongest();
	else if (k == KEY_EQUALS && s_in) {  /* squelch_tick sees how long it is held */
		s_eq = true;
		s_eq_at = gAppsUptimeMs;
	}
	draw(false);
	return APPS_STAY;
}

static AppsResult_t tick(bool full)
{
	bool was = s_open, mon = s_mon;
	bool now = (s_ms = (uint16_t)(s_ms + APP_TICK_MS)) >= 250u;

	if (gVfo.squelch != s_sq) {          /* changed while the app is open */
		begin();
		tune(s_ch);
	}
	squelch_tick();
	if (was != s_open)
		apply();
	if (now) {
		s_ms = 0;
		s_level = RADIO_ProbeLevel();
	}
	if (now || full || was != s_open || mon != s_mon)
		draw(full);
	return APPS_STAY;
}

const AppDef_t APP_WEATHER = { "WEATHER", enter, key, tick, leave, false, false,
	TR_E(TR_NOAA_CANADA_WEATHER_1_7_CHAN), 0 };
#endif
