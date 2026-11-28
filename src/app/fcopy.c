/* Open-UV5R-Mini: frequency copy (ENABLE_APP_FCOPY), as on the UV-5R and the UV-K5's scanner: hold another radio
 * close and key it; this one finds its frequency with the BK4819's frequency counter, then its sub-audio tone, and
 * MENU puts both in the VFO.
 *
 * The BK4819's frequency scan (UV-K5 community, egzumer's driver/bk4819.c, not checked on this radio): REG_32 =
 * 0x0245 runs it, 0x0244 stops it; REG_0D bit 15 clear = a result, the frequency in 10 Hz = (REG_0D & 0x7FF) << 16 |
 * REG_0E. It only hears a strong signal (a radio a metre or two away). The front end (VHF below 300 MHz, else UHF)
 * is chosen with 0. Two counts within 2 kHz of each other make a frequency (rounded to 2.5 kHz); then the chip's tone
 * scan (BK4819_CssScanStart, as the menu's tone scan) listens there for up to 6 s.
 *
 * Keys: 0 band (VHF/UHF), MENU save to the VFO (frequency and tone, the radio's tone-scan setting for which), * again,
 * EXIT back. */
#include "app/apps.h"
#if APP_FCOPY_ENABLE
#include "app/app.h"
#include "app/keys.h"
#include "store/settings.h"
#include "driver/bk4819.h"
#include "driver/system.h"
#include "radio/radio.h"
#include "radio/tones.h"
#include "ui/screen_apps.h"

enum { ST_FREQ, ST_TONE, ST_DONE };

static UiInfo_t s_p;
static uint8_t  s_st;
static bool     s_uhf = true;
static uint32_t s_f, s_last;             /* 10 Hz */
static uint16_t s_tone, s_tone_last;
static uint8_t  s_same;
static uint16_t s_ms, s_tone_ms;
static char     s_fs[14], s_ts[10], s_raw[14];

static void counter(bool on)
{
	BK4819_WriteRegister(0x32, on ? 0x0245u : 0x0244u);
}

static void listen_band(void)
{
	/* RADIO_ProbeRssi sets the front end for the band and turns the receiver on there */
	(void)RADIO_ProbeRssi(s_uhf ? 44600000u : 14600000u, 0);
	counter(false);
	counter(true);
}

static void show(void)
{
	char *p;

	if (s_f) {
		p = APPS_FormatMhz(s_fs, s_f);
		*p = 0;
	} else
		s_fs[0] = '-', s_fs[1] = 0;
	if (s_tone)
		TONE_Format(s_ts, s_tone);
	else {
		const char *t = s_st == ST_FREQ ? "-" : s_st == ST_TONE ? "..." : "NONE";
		for (p = s_ts; (*p = *t) != 0; p++, t++)
			;
	}
	s_p.title = "FREQ COPY";
	s_p.label[0] = "BAND";      s_p.value[0] = s_uhf ? "UHF 300-520" : "VHF 136-300";
	s_p.label[1] = "STEP";      s_p.value[1] = s_st == ST_FREQ ? "FREQUENCY..." : s_st == ST_TONE ? "TONE..." : "DONE";
	s_p.label[2] = "FREQUENCY"; s_p.value[2] = s_fs;
	s_p.label[3] = "TONE";      s_p.value[3] = s_ts;
	s_p.label[4] = "LAST COUNT"; s_p.value[4] = s_raw;
	s_p.hint = s_st == ST_FREQ ? "KEY THE RADIO  0 BAND" : "MENU SAVE  * AGAIN";
}

static void restart(void)
{
	s_st = ST_FREQ;
	s_f = s_last = 0;
	s_tone = s_tone_last = 0;
	s_same = 0;
	s_ms = s_tone_ms = 0;
	s_raw[0] = '-', s_raw[1] = 0;
	listen_band();
	show();
}

static void enter(void)
{
	RADIO_ProbeBegin();                  /* the receiver is ours: audio off */
	s_uhf = gVfo.freq >= 30000000u;
	restart();
	UI_InfoDraw(&s_p, true);
}

static void leave(void)
{
	counter(false);
	RADIO_ProbeEnd();                    /* REG_51 and the VFO back (RADIO_Apply) */
}

static AppsResult_t key(KEY_Code_t k)
{
	if (k == KEY_ACT_EXIT)
		return APPS_EXIT;
	if (k == KEY_0 && s_st == ST_FREQ) {
		s_uhf = !s_uhf;
		restart();
	} else if (k == KEY_STAR)
		restart();
	else if (k == KEY_ACT_MENU && s_f) {
		gAppsTune = s_f;
		if (s_tone) {
			if (gStock.raw[0x2B] != 2)
				gVfo.rx_tone = s_tone;
			if (gStock.raw[0x2B] != 1)
				gVfo.tx_tone = s_tone;
		}
		RADIO_Beep(1200, 120);
		return APPS_TUNE;
	}
	UI_InfoDraw(&s_p, true);
	return APPS_STAY;
}

static AppsResult_t tick(bool full)
{
	bool changed = false;

	if ((s_ms = (uint16_t)(s_ms + APP_TICK_MS)) < 100u)
		goto draw;
	s_ms = 0;
	if (s_st == ST_FREQ) {
		uint16_t hi = BK4819_ReadRegister(0x0D);
		if (!(hi & 0x8000u)) {
			uint32_t f = (uint32_t)(hi & 0x7FFu) << 16 | BK4819_ReadRegister(0x0E);
			char *p = APPS_FormatMhz(s_raw, f);
			*p = 0;
			changed = true;
			bool in_band = s_uhf ? (f >= 30000000u && f <= 52000000u) : (f >= 13600000u && f < 30000000u);
			if (in_band && s_last && (f > s_last ? f - s_last : s_last - f) <= 200u) {
				if (++s_same >= 2u) {
					s_f = (f + 125u) / 250u * 250u;   /* 2.5 kHz */
					counter(false);
					(void)RADIO_ProbeRssi(s_f, 3200);
					BK4819_CssScanStart();
					s_st = ST_TONE;
					s_tone_ms = 0;
					RADIO_Beep(1000, 60);
				}
			} else
				s_same = 0;
			s_last = in_band ? f : 0;
			if (s_st == ST_FREQ) {       /* count again */
				counter(false);
				counter(true);
			}
		}
	} else if (s_st == ST_TONE) {
		uint32_t v;
		uint16_t t = 0;
		switch (BK4819_CssScanRead(&v)) {
		case BK4819_TONE_CTCSS: t = TONE_FromCtcss(v); break;
		case BK4819_TONE_DCS_N: t = TONE_FromDcsWord(v); break;
		default: break;
		}
		if (t && t == s_tone_last) {
			s_tone = t;
			s_st = ST_DONE;
			changed = true;
		}
		s_tone_last = t;
		if ((s_tone_ms = (uint16_t)(s_tone_ms + 100u)) >= 6000u && s_st == ST_TONE) {
			s_st = ST_DONE;          /* no tone */
			changed = true;
		}
	}
	if (changed)
		show();
draw:
	if (changed || full)
		UI_InfoDraw(&s_p, full);
	return APPS_STAY;
}

const AppDef_t APP_FCOPY = { "FREQ COPY", enter, key, tick, leave, false, false,
	"KEY THE OTHER RADIO\nA METRE AWAY\n0       VHF / UHF\nMENU    SAVE TO VFO\n*       AGAIN\nEXIT    LEAVE" };
#endif
