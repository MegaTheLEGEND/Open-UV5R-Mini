/* Open-UV5R-Mini: FM broadcast radio (ENABLE_APP_FM), 64-108 MHz, on the AC695N's own FM receiver through the
 * speaker (platform/jl_sdk/fmrx.h). Stock has one too (its FM RADIO side-key action); this is ours, on JieLi's FM
 * library from the public SDK.
 *
 * Keys: UP/DOWN 100 kHz; digits type a frequency (4 digits from 100 MHz up, "1015" = 101.5, else 3, "885" = 88.5;
 * MENU takes it early); = searches up to the next station; * and # volume; MENU opens the nine presets (MENU or 1-9
 * plays one, = saves the station there, 0 twice deletes it); V/M plays the next preset; EXIT goes back. PTT closes it (the BK4819
 * has the speaker again) as for the other apps. The BK4819's receiver is held quiet while FM plays (RADIO_Probe*).
 *
 * It does not start by itself (Sean's first try, 2026-11-24, restarted the radio during the start): the screen first
 * shows how far the last start got (breadcrumbs that survive a restart, fmrx.h), then MENU starts the FM radio, 1 the
 * FM receiver alone (no sound), 2 the DAC alone with a 1 kHz tone.
 *
 * Once running, the three dim lines are (Sean, 2026-11-24): S = how far the start got (9 = all),
 * CK = the clock registers 0x1E0008 / 0x1E000C, H = heap bytes, A = library asserts; IRQ/s should be about 1302 and
 * OUT/s about 48000 when the CPU keeps up. Not tried on a radio yet.
 *
 * Transmit (ENABLE_APP_FMTX, off by default; platform/jl_sdk/fmtx.h): 0 (before any digit) switches the FM block from
 * receiving to transmitting on the same frequency (87.5-108 MHz) and back. While on air: = picks the sound (carrier,
 * 1 kHz tone, a Morse ID), * and # the power (0-3), tuning as when listening; it stops by itself after 15 minutes.
 * The output is the MCU's PB11 with no antenna: range of a few metres, the low-power unlicensed kind. */
#include "lang/lang.h"
#include "app/apps.h"
#if APP_FM_ENABLE
#include "app/app.h"
#include "app/bcast.h"
#include "app/fmdiag.h"
#include "app/keys.h"
#include "platform/jl_sdk/fmrx.h"
#if APP_FMTX_ENABLE
#include "platform/jl_sdk/fmtx.h"
#endif
#include "radio/radio.h"
#include "app/audiolink.h"
#include "radio/rds.h"
#include "ui/screen_apps.h"
#include "driver/system.h"
#include "driver/extflash.h"
#include "driver/st7735s.h"
#include "store/channels.h"
#include "ui/font.h"
#include "ui/helper.h"
#include "ui/status.h"
#include "ui/theme.h"
#if !APP_FMTX_ENABLE
#include "app/fmdigits.inc"
#endif

#define FM_SEEK_STEP 100u                /* kHz */
#if APP_FMTX_ENABLE
#define APP_FMTX_HELP TR_0_TRANSMIT
#define APP_FMTX_HELP_E TR_E(TR_0_TRANSMIT)
#else
#define APP_FMTX_HELP ""
#define APP_FMTX_HELP_E ""
#endif
#if APP_FMTX_ENABLE
static bool s_tx;                        /* on air (fmtx.h) */
#define APP_FMTX_ON() s_tx
#else
#define APP_FMTX_ON() false
#endif

static UiFm_t   s_f;
static uint32_t s_khz = 100700u;         /* kept while the radio is on */
static uint8_t  s_vol = 10;
static uint32_t s_typed_v;
static uint8_t  s_typed;
static bool     s_seek;
static uint32_t s_seek_from;
static bool     s_seek_first;             /* the next probe starts the scan: the library is told where from */
static uint16_t s_seek_left;              /* probes left, for a start that is off the 100 kHz grid */
static uint16_t s_ms, s_msg_ms;
static bool     s_ok, s_started;
static uint32_t s_mode;
static uint8_t  s_rt_len, s_rt_off;      /* RDS radio text: its length, where the scrolling window starts */
static uint16_t s_rt_ms;
static uint8_t  s_view;                  /* what is on the screen */
enum { V_MAIN, V_RDS, V_LIST };

/* The presets: nine, three in each of three 32-byte records of the external flash (store/channels.h STORE_PRESETS):
 * 'F', a sum, then for each its frequency (10 kHz units, low byte first, 0 = empty) and 8 characters of name. */
#define PRESETS 9u
typedef struct { uint8_t lo, hi; char name[8]; } Preset_t;
static Preset_t s_pre[PRESETS];
static uint8_t  s_sel;                   /* the list's row */
static uint8_t  s_del;                   /* 0 pressed once on this row (+ 1) */
static uint8_t  s_name_to, s_name_s;     /* saved before its RDS name was known: the preset + 1, seconds it has been the same */
static UiRds_t  s_r;

static void draw(bool full);

static char *put_hex(char *p, uint32_t v, int digits)
{
	for (int i = digits - 1; i >= 0; i--) {
		uint32_t d = (v >> (4 * i)) & 0xFu;
		*p++ = (char)(d < 10u ? '0' + d : 'A' + d - 10u);
	}
	*p = 0;
	return p;
}

static void copy(char *d, const char *s, unsigned n)
{
	while (n-- > 1 && *s)
		*d++ = *s++;
	*d = 0;
}

#if APP_FMTX_ENABLE
static char *copy_to(char *d, const char *s)
{
	while (*s)
		*d++ = *s++;
	*d = 0;
	return d;
}
#endif

static void freq_text(void)
{
	char *p = APPS_PutInt(s_f.freq, (int)(s_khz / 1000u));
	*p++ = '.';
	*p++ = (char)('0' + s_khz / 100u % 10u);
	*p = 0;
}

#if UI_LANGUAGE == 9
static void say(const char *t, bool warn)
{
	s_f.bottom = t;                      /* a static hint: a UTF-8 Han is 3 bytes, so no copy into a 21 byte buffer */
	s_f.bottom_warn = warn;
	s_msg_ms = 2000;
}
#else
static void say(const char *t, bool warn)
{
	copy(s_f.bottom, t, sizeof s_f.bottom);
	s_f.bottom_warn = warn;
	s_msg_ms = 2000;
}
#endif

#if UI_LANGUAGE == 9
static void hint(void)
{
	s_f.bottom = s_seek ? TR_SEARCHING : TR_FM_HINT;
	s_f.bottom_warn = false;
}
#else
static void hint(void)
{
	copy(s_f.bottom, s_seek ? TR_SEARCHING : TR_FM_HINT, sizeof s_f.bottom);
	s_f.bottom_warn = false;
}
#endif

#if UI_LANGUAGE == 9
static void typed_text(void)
{
	static char s_typed[20];             /* "TUNE " and four digits and the cursor, at most */
	char *p = s_typed;

	copy(p, TR_TUNE, sizeof s_typed);
	while (*p)
		p++;
	p = APPS_PutInt(p, (int)s_typed_v);
	*p++ = '_';
	*p = 0;
	s_f.bottom = s_typed;
	s_f.bottom_warn = true;
	s_msg_ms = 0;
}
#else
static void typed_text(void)
{
	char *p = s_f.bottom;

	copy(p, TR_TUNE, sizeof s_f.bottom);
	while (*p)
		p++;
	p = APPS_PutInt(p, (int)s_typed_v);
	*p++ = '_';
	*p = 0;
	s_f.bottom_warn = true;
	s_msg_ms = 0;
}
#endif

/* the radio text window: 21 characters of it, scrolling when it is longer */
static void rt_window(void)
{
	const char *rt = RDS_Info()->rt;
	unsigned i;

	if (s_rt_len <= 21u) {
		for (i = 0; i < s_rt_len; i++)
			s_f.rt[i] = rt[i];
		s_f.rt[i] = 0;
		return;
	}
	for (i = 0; i < 21u; i++) {          /* round and round, three spaces between the end and the start */
		unsigned k = (s_rt_off + i) % (s_rt_len + 3u);
		s_f.rt[i] = k < s_rt_len ? rt[k] : ' ';
	}
	s_f.rt[21] = 0;
}

/* RDS changed: the station name (once its PI is known) and the radio text */
static void rds_text(void)
{
	const RdsInfo_t *r = RDS_Info();
	unsigned n = 64;

	if (r->pi)
		copy(s_f.ps, r->ps, sizeof s_f.ps);
	else
		s_f.ps[0] = 0;
	while (n && r->rt[n - 1u] == ' ')
		n--;
	if (n != s_rt_len)
		s_rt_off = 0;
	s_rt_len = (uint8_t)n;
	rt_window();
}

/* "98.9" style: tenths of MHz */
static char *put_mhz(char *p, uint32_t tenths)
{
	p = APPS_PutInt(p, (int)(tenths / 10u));
	*p++ = '.';
	*p++ = (char)('0' + tenths % 10u);
	*p = 0;
	return p;
}

static char *put_str(char *p, const char *t)
{
	while (*t)
		*p++ = *t++;
	*p = 0;
	return p;
}

static char *put_2(char *p, unsigned v)
{
	*p++ = (char)('0' + v / 10u % 10u);
	*p++ = (char)('0' + v % 10u);
	*p = 0;
	return p;
}

/* the RDS page: everything the decoder has */
static void rds_page(bool full)
{
	const RdsInfo_t *r = RDS_Info();
	char *p, cs[5];

	for (unsigned i = 0; i < UI_RDS_LINES; i++)
		s_r.line[i][0] = 0;
	put_mhz(s_r.right, s_khz / 100u);

	p = put_str(s_r.line[0], TR_PI);               /* "PI 7B33 WOPN ECC A0" */
	if (r->pi) {
		p = put_hex(p, r->pi, 4);
		RDS_CallSign(r->pi, cs);
		if (cs[0]) {
			*p++ = ' ';
			p = put_str(p, cs);
		}
	} else
		p = put_str(p, "----");
	if (r->ecc) {
		p = put_str(p, TR_ECC);
		put_hex(p, r->ecc, 2);
	}
	p = put_str(s_r.line[1], TR_PS);
	put_str(p, r->ps);
	p = put_str(s_r.line[2], TR_PTY);
	p = APPS_PutInt(p, r->pty);
	*p++ = ' ';
	put_str(p, RDS_PtyName(r->pty));
	p = put_str(s_r.line[3], TR_PTYN);
	put_str(p, r->ptyn);
	p = put_str(s_r.line[4], r->tp ? TR_TP1 : TR_TP0);   /* "TP1 TA0 MUSIC DI 0001"; a line is 21 */
	p = put_str(p, r->ta ? TR_TA1 : TR_TA0);
	p = put_str(p, r->ms ? TR_MUSIC_DI : TR_SPCH_DI);
	for (int b = 3; b >= 0; b--)
		*p++ = (char)('0' + ((r->di >> b) & 1u));
	*p = 0;
	if (r->ct) {                                     /* "UTC 2026-11-27 07:45", "LOCAL 02:45 -5.0H" */
		int32_t m;
		p = put_str(s_r.line[5], TR_UTC);
		p = APPS_PutInt(p, r->ct_year);
		*p++ = '-';
		p = put_2(p, r->ct_month);
		*p++ = '-';
		p = put_2(p, r->ct_day);
		*p++ = ' ';
		p = put_2(p, r->ct_hour);
		*p++ = ':';
		put_2(p, r->ct_min);
		m = (int32_t)r->ct_hour * 60 + r->ct_min + r->ct_offset * 30;
		m = (m % 1440 + 1440) % 1440;
		p = put_str(s_r.line[6], TR_LOCAL);
		p = put_2(p, (unsigned)(m / 60));
		*p++ = ':';
		p = put_2(p, (unsigned)(m % 60));
		*p++ = ' ';
		*p++ = r->ct_offset < 0 ? '-' : '+';
		{
			unsigned h = (unsigned)(r->ct_offset < 0 ? -r->ct_offset : r->ct_offset);
			p = APPS_PutInt(p, (int)(h / 2u));
			p = put_str(p, h & 1u ? ".5H" : ".0H");
		}
	} else
		put_str(s_r.line[5], TR_UTC_NOT_YET_4A);
	p = put_str(s_r.line[7], "AF");                  /* as many as fit */
	for (unsigned i = 0; i < r->naf && p - s_r.line[7] <= 15; i++) {
		*p++ = ' ';
		p = put_mhz(p, 875u + r->af[i]);
	}
	for (unsigned l = 0; l < 3u; l++) {             /* radio text, 3 lines */
		for (unsigned i = 0; i < 21u; i++)
			s_r.line[8 + l][i] = r->rt[21u * l + i];
		s_r.line[8 + l][21] = 0;
	}
	p = put_str(s_r.line[11], r->sync ? "S " : "- ");   /* "S P 109/199 0 2 4 A" */
	p = put_str(p, r->pilot ? "P " : "- ");
	p = APPS_PutInt(p, (int)(r->blocks_ok > 9999u ? 9999u : r->blocks_ok));
	*p++ = '/';
	p = APPS_PutInt(p, (int)(r->blocks_bad > 9999u ? 9999u : r->blocks_bad));
	for (unsigned t = 0; t < 16u && p - s_r.line[11] < 19; t++)   /* group types seen, hex */
		if (r->group_seen & (1u << t)) {
			*p++ = ' ';
			*p++ = (char)(t < 10u ? '0' + t : 'A' + t - 10u);
		}
	*p = 0;
	UI_RdsDraw(&s_r, full);
}

/* ------------------------------------------------------------------------------------------- presets */
static uint32_t pre_khz(unsigned i) { return (uint32_t)(s_pre[i].lo | s_pre[i].hi << 8) * 10u; }

static uint8_t pre_sum(const uint8_t *r)
{
	uint8_t s = 0x5A;

	for (unsigned i = 2; i < CHANNEL_SIZE; i++)
		s = (uint8_t)(s + r[i]);
	return s;
}

static void pre_load(void)
{
	uint8_t r[CHANNEL_SIZE];

	for (unsigned i = 0; i < PRESETS; i++) {
		uint8_t *to = (uint8_t *)&s_pre[i];
		bool ok;

		if (i % 3u == 0 && gAppsFlashOk)
			EXTFLASH_Read(STORE_PRESETS + i / 3u * CHANNEL_SIZE, r, sizeof r);
		ok = gAppsFlashOk && r[0] == 'F' && r[1] == pre_sum(r);
		for (unsigned k = 0; k < sizeof s_pre[0]; k++)
			to[k] = ok ? r[2u + i % 3u * sizeof s_pre[0] + k] : 0;
		if (pre_khz(i) < FMRX_MIN_KHZ || pre_khz(i) > FMRX_MAX_KHZ)
			to[0] = to[1] = 0;
	}
}

static bool pre_save(unsigned i)         /* the record preset i is in */
{
	uint8_t r[CHANNEL_SIZE];
	const uint8_t *from = (const uint8_t *)&s_pre[i / 3u * 3u];

	r[0] = 'F';
	for (unsigned k = 0; k < 3u * sizeof s_pre[0]; k++)
		r[2u + k] = from[k];
	r[1] = pre_sum(r);
	return gAppsFlashOk && STORE_Put(STORE_PRESETS + i / 3u * CHANNEL_SIZE, r) == 0;
}

static int pre_now(void)                 /* the preset that is playing, or -1 */
{
	for (unsigned i = 0; i < PRESETS; i++)
		if (pre_khz(i) == s_khz)
			return (int)i;
	return -1;
}

static bool pre_name(unsigned i)         /* the station's RDS name into preset i; false: it has none yet */
{
	bool any = false;

	for (unsigned k = 0; k < sizeof s_pre[i].name; k++) {
		char c = s_f.ps[0] ? s_f.ps[k] : 0;
		s_pre[i].name[k] = c >= ' ' && c <= '~' ? c : ' ';
		any |= s_pre[i].name[k] != ' ';
	}
	return any;
}

static void pre_set(unsigned i, bool on)
{
	Preset_t was = s_pre[i];

	s_name_to = 0;
	s_pre[i] = (Preset_t){ 0 };
	if (on) {
		s_pre[i].lo = (uint8_t)(s_khz / 10u);
		s_pre[i].hi = (uint8_t)(s_khz / 10u >> 8);
		if (!pre_name(i))
			s_name_to = (uint8_t)(i + 1u);
		s_name_s = 0;
	}
	if (!pre_save(i)) {
		s_pre[i] = was;
		s_name_to = 0;
		say(TR_SAVE_FAILED, true);
		return;
	}
	if (on) {
		char t[22];
		char *p = put_str(t, TR_PRESET_SAVED);
		*p++ = (char)('1' + i);
		*p = 0;
		say(t, false);
	}
}

/* once a second: a preset saved before its name came gets it when it has been the same for 3 s (some stations send
 * the song in pieces instead of a name) */
static void pre_late_name(void)
{
	unsigned i = s_name_to - 1u;
	char was[8];
	bool same = true;

	if (!s_name_to)
		return;
	if (pre_khz(i) != s_khz) {
		s_name_to = 0;
		return;
	}
	for (unsigned k = 0; k < sizeof was; k++)
		was[k] = s_pre[i].name[k];
	if (!pre_name(i))
		return;
	for (unsigned k = 0; k < sizeof was; k++)
		same &= was[k] == s_pre[i].name[k];
	s_name_s = same ? (uint8_t)(s_name_s + 1u) : 0;
	if (s_name_s >= 3u) {
		s_name_to = 0;
		(void)pre_save(i);
	}
}

/* ------------------------------------------------------------------------------------------- the screen
 *   y 0-10    title bar: "FM RADIO", STEREO
 *   y 15-22   signal bars, volume
 *   y 28-53   the frequency
 *   y 59-69   the dial: the needle, a mark for each preset
 *   y 74-87   RDS station name          (74-104: the three lines of a debug build, or of the transmitter)
 *   y 91-98   RDS radio text
 *   y 102-113 the nine presets: lit = playing, gray = saved, a dim number = empty
 *   y 118     what the keys do, or a message
 * Only the parts that changed are drawn: each has a sum of what it shows. */
enum { P_TITLE, P_TOP, P_FREQ, P_DIAL, P_NAME, P_TEXT, P_PRE, P_BOTTOM, P_COUNT };
static uint16_t s_shown[P_COUNT];

static uint16_t sum_of(uint16_t h, const void *p, unsigned n)
{
	const uint8_t *b = p;

	while (n--)
		h = (uint16_t)((h ^ *b++) * 40503u + (h >> 9));
	return h;
}

static uint16_t sum_str(uint16_t h, const char *t)
{
	while (*t)
		h = sum_of(h, t++, 1);
	return h;
}

static bool changed(unsigned part, uint16_t h, bool full)
{
	if (!full && s_shown[part] == h)
		return false;
	s_shown[part] = h;
	return true;
}

#if !APP_FMTX_ENABLE
static uint16_t mix(uint16_t c, unsigned q)   /* q / 3 of a color, on black */
{
	return (uint16_t)(((c >> 11) * q / 3u) << 11 | ((c >> 5 & 63u) * q / 3u) << 5 | (c & 31u) * q / 3u);
}

#endif

#define FREQ_W 104u                      /* the digits are in the middle of this, "MHZ" beside it */
#if APP_FMTX_ENABLE                      /* no room for the large digits with transmit in: the font, three times its size */
static void draw_freq(void)
{
#if UI_LANGUAGE == 9
	/* the core font is 6 x 12 here, so twice its size is the 24 px the stock 6 x 8 face gets at three times:
	 * three times would make the digits 36 px and they would sit on the dial */
	ST7735S_FillRect(0, 30, FREQ_W, 26, COLOR_BG);
	UI_PrintString(s_f.freq, (uint8_t)((FREQ_W - 12u * FONT_Length(s_f.freq)) / 2u + 2u), 32, COLOR_TEXT, COLOR_BG, 2);
}
#else
	ST7735S_FillRect(0, 28, FREQ_W, 26, COLOR_BG);
	UI_PrintString(s_f.freq, (uint8_t)((FREQ_W - 18u * FONT_Length(s_f.freq)) / 2u + 2u), 30, COLOR_TEXT, COLOR_BG, 3);
}
#endif
}
#else
static void draw_freq(void)
{
	unsigned n = FONT_Length(s_f.freq), w = 16u * (n - 1u) + 6u, x0 = (FREQ_W - w) / 2u + 2u;
	uint16_t ink[4];

	for (unsigned q = 0; q < 4u; q++)
		ink[q] = mix(COLOR_TEXT, q);
	ST7735S_SetWindow(0, 28, FREQ_W, DIGIT_H);
	for (unsigned y = 0; y < DIGIT_H; y++) {
		unsigned x = 0;

		for (; x < x0; x++)
			ST7735S_PushPixel(COLOR_BG);
		for (unsigned i = 0; i < n; i++) {
			unsigned d = (unsigned)(s_f.freq[i] - '0'), cw = d < 10u ? 16u : 6u;

			for (unsigned c = 0; c < cw; c++, x++) {
				unsigned q = 0, at = y * DIGIT_W + c;

				if (d < 10u)
					q = c < DIGIT_W ? DIGITS[d][at >> 2] >> (at & 3u) * 2u & 3u : 0u;
				else if (c >= 1u && c < 4u && y >= DIGIT_H - 4u && y < DIGIT_H - 1u)
					q = 3;
				ST7735S_PushPixel(ink[q]);
			}
		}
		for (; x < FREQ_W; x++)
			ST7735S_PushPixel(COLOR_BG);
	}
	ST7735S_End();
}
#endif

static unsigned dial_x(uint32_t khz, uint32_t lo, uint32_t span) { return 4u + (khz - lo) * 118u / span; }

static void draw_dial(void)
{
	/* 64-88 MHz or 87-108: what the station is in */
	uint32_t lo = s_khz < 87500u ? 64000u : 87000u, span = s_khz < 87500u ? 24000u : 21000u;

	ST7735S_FillRect(0, 57, LCD_WIDTH, 13, COLOR_BG);
	for (uint32_t f = lo; f <= lo + span; f += 1000u) {
		bool five = f % 5000u == 0;
		ST7735S_FillRect((uint8_t)dial_x(f, lo, span), five ? 63 : 66, 1, five ? 6 : 3, five ? COLOR_DIM : COLOR_FAINT);
	}
	for (unsigned i = 0; i < PRESETS; i++) {
		uint32_t f = pre_khz(i);
		if (f >= lo && f <= lo + span)
			ST7735S_FillRect((uint8_t)dial_x(f, lo, span), 58, 2, 2, COLOR_INFO);
	}
	ST7735S_FillRect((uint8_t)dial_x(s_khz, lo, span), 58, 2, 11, COLOR_ACCENT);
}

#if UI_LANGUAGE == 9
static uint8_t s_diag_pitch = 9;      /* 9 px for the ascii counters, 15 for two lines of 12 px Chinese */
#endif

#if UI_LANGUAGE == 9
static void draw_main(bool full)
{
	bool diag = s_f.diag[0][0] || s_f.diag[1][0] || s_f.diag[2][0];
	int now = pre_now();
	uint8_t bars = (uint8_t)((s_f.level + 19u) / 20u), v[2] = { bars, s_f.vol };
	uint16_t h;

	if (full)
		ST7735S_FillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, COLOR_BG);
	/* route A adaptation: the fork's source only builds with APP_FMTX_ENABLE=1 here; APP_FMTX_ON() keeps
	 * the stock default APP_FMTX_ENABLE=0 compiling (it folds to false). */
	if (changed(P_TITLE, (uint16_t)(s_f.stereo | (APP_FMTX_ON() ? 2u : 0u)), full))
		UI_TitleBar(TR_FM_RADIO, APP_FMTX_ON() ? TR_TRANSMIT : s_f.stereo ? TR_STEREO : "");  /* on air, not stereo */
	if (changed(P_TOP, sum_of(1, v, sizeof v), full)) {
		char b[24];
		char *p = APPS_PutInt(put_str(b, "VOL "), s_f.vol);   /* no room for 音量: the bars need their half */
		unsigned n = FONT_Length(b);

		*p = 0;
		for (unsigned i = 0; i < 5u; i++) {
			uint8_t t = (uint8_t)(2u + 2u * i);       /* 2..10 px, sharing the 15..26 band with VOL on the right */
			ST7735S_FillRect((uint8_t)(4u + 4u * i), (uint8_t)(26u - t), 3, t, i < bars ? COLOR_RX : COLOR_FAINT);
		}
		ST7735S_FillRect(64, 15, 64, 8, COLOR_BG);
		UI_PrintString(b, (uint8_t)(125u - 6u * n), 15, COLOR_DIM, COLOR_BG, 1);
	}
	if (changed(P_FREQ, sum_str(1, s_f.freq), full)) {
		draw_freq();
		if (full)
			UI_PrintString("MHZ", 107, 44, COLOR_DIM, COLOR_BG, 1);
	}
	h = sum_of(1, &s_khz, sizeof s_khz);
	for (unsigned i = 0; i < PRESETS; i++)
		h = sum_of(h, &s_pre[i], 2);
	if (changed(P_DIAL, h, full))
		draw_dial();
	if (diag) {
		h = 7;
		for (unsigned i = 0; i < 3u; i++)
			h = sum_str((uint16_t)(h + 1u), s_f.diag[i]);
		if (changed(P_NAME, h, full)) {
			uint8_t pitch = s_diag_pitch;

			ST7735S_FillRect(0, 74, LCD_WIDTH, (uint8_t)(pitch * 3u <= 25u ? 25u : 27u), COLOR_BG);
			for (unsigned i = 0; i < 3u; i++)
				UI_PrintPadded(s_f.diag[i], 2, (uint8_t)(73u + pitch * i), COLOR_DIM, COLOR_BG, 21);
		}
		s_shown[P_TEXT] = 0;
	} else {
		if (changed(P_NAME, sum_str(1, s_f.ps), full)) {
			unsigned n = FONT_Length(s_f.ps), a = 0;

			while (n && s_f.ps[n - 1u] == ' ')
				n--;
			while (a < n && s_f.ps[a] == ' ')
				a++;
			ST7735S_FillRect(0, 73, LCD_WIDTH, 17, COLOR_BG);
			if (a < n) {
				char t[9];
				copy(t, s_f.ps + a, n - a + 1u);
				UI_PrintString(t, (uint8_t)(64u - 6u * (n - a)), 74, COLOR_TEXT, COLOR_BG, 2);
			}
		}
		const char *rt = AUDIO_On() ? TR_RDS_PAUSED : s_f.rt;   /* Listen stops the decoder: say so */
		if (changed(P_TEXT, sum_str(1, rt), full)) {
			unsigned n = FONT_Length(rt);
			if (n < 21u)                     /* a short text in the middle, a long one from edge to edge */
				ST7735S_FillRect(0, 91, LCD_WIDTH, 8, COLOR_BG);
			UI_PrintString(rt, (uint8_t)(64u - 3u * n), 91, COLOR_INFO, COLOR_BG, 1);
		}
	}
	h = (uint16_t)(now + 2);
	for (unsigned i = 0; i < PRESETS; i++)
		h = (uint16_t)(h * 3u + (pre_khz(i) != 0));
	if (changed(P_PRE, h, full))
		for (unsigned i = 0; i < PRESETS; i++) {
			bool on = (int)i == now, has = pre_khz(i) != 0;
			uint16_t bg = on ? COLOR_ACCENT : has ? COLOR_FAINT : COLOR_BG;
			char c[2] = { (char)('1' + i), 0 };

			ST7735S_FillRect((uint8_t)(1u + 14u * i), 102, 13, 12, bg);
			UI_PrintString(c, (uint8_t)(5u + 14u * i), 102, has ? COLOR_TEXT : COLOR_FAINT, bg, 1);
		}
	if (changed(P_BOTTOM, sum_str((uint16_t)(1u + s_f.bottom_warn), s_f.bottom), full))
		UI_PrintPadded(s_f.bottom, 2, 116, s_f.bottom_warn ? COLOR_WARN : COLOR_DIM, COLOR_BG, 21);
}
#else
static void draw_main(bool full)
{
	bool diag = s_f.diag[0][0] || s_f.diag[1][0] || s_f.diag[2][0];
	int now = pre_now();
	uint8_t bars = (uint8_t)((s_f.level + 19u) / 20u), v[2] = { bars, s_f.vol };
	uint16_t h;

	if (full)
		ST7735S_FillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, COLOR_BG);
	if (changed(P_TITLE, s_f.stereo, full))
		UI_TitleBar(TR_FM_RADIO, s_f.stereo ? TR_STEREO : "");
	if (changed(P_TOP, sum_of(1, v, sizeof v), full)) {
		char b[24];
		char *p = APPS_PutInt(put_str(b, TR_VOL), s_f.vol);
		unsigned n = FONT_Length(b);

		*p = 0;
		for (unsigned i = 0; i < 5u; i++) {
			uint8_t t = (uint8_t)(2u + 3u * i / 2u);
			ST7735S_FillRect((uint8_t)(4u + 4u * i), (uint8_t)(23u - t), 3, t, i < bars ? COLOR_RX : COLOR_FAINT);
		}
		ST7735S_FillRect(64, 15, 64, 8, COLOR_BG);
		UI_PrintString(b, (uint8_t)(125u - 6u * n), 15, COLOR_DIM, COLOR_BG, 1);
	}
	if (changed(P_FREQ, sum_str(1, s_f.freq), full)) {
		draw_freq();
		if (full)
			UI_PrintString("MHZ", 107, 46, COLOR_DIM, COLOR_BG, 1);
	}
	h = sum_of(1, &s_khz, sizeof s_khz);
	for (unsigned i = 0; i < PRESETS; i++)
		h = sum_of(h, &s_pre[i], 2);
	if (changed(P_DIAL, h, full))
		draw_dial();
	if (diag) {
		h = 7;
		for (unsigned i = 0; i < 3u; i++)
			h = sum_str((uint16_t)(h + 1u), s_f.diag[i]);
		if (changed(P_NAME, h, full)) {
			ST7735S_FillRect(0, 74, LCD_WIDTH, 25, COLOR_BG);
			for (unsigned i = 0; i < 3u; i++)
				UI_PrintPadded(s_f.diag[i], 2, (uint8_t)(73u + 9u * i), COLOR_DIM, COLOR_BG, 21);
		}
		s_shown[P_TEXT] = 0;
	} else {
		if (changed(P_NAME, sum_str(1, s_f.ps), full)) {
			unsigned n = FONT_Length(s_f.ps), a = 0;

			while (n && s_f.ps[n - 1u] == ' ')
				n--;
			while (a < n && s_f.ps[a] == ' ')
				a++;
			ST7735S_FillRect(0, 73, LCD_WIDTH, 17, COLOR_BG);
			if (a < n) {
				char t[9];
				copy(t, s_f.ps + a, n - a + 1u);
				UI_PrintString(t, (uint8_t)(64u - 6u * (n - a)), 74, COLOR_TEXT, COLOR_BG, 2);
			}
		}
		const char *rt = AUDIO_On() ? TR_RDS_PAUSED : s_f.rt;   /* Listen stops the decoder: say so */
		if (changed(P_TEXT, sum_str(1, rt), full)) {
			unsigned n = FONT_Length(rt);
			if (n < 21u)                     /* a short text in the middle, a long one from edge to edge */
				ST7735S_FillRect(0, 91, LCD_WIDTH, 8, COLOR_BG);
			UI_PrintString(rt, (uint8_t)(64u - 3u * n), 91, COLOR_INFO, COLOR_BG, 1);
		}
	}
	h = (uint16_t)(now + 2);
	for (unsigned i = 0; i < PRESETS; i++)
		h = (uint16_t)(h * 3u + (pre_khz(i) != 0));
	if (changed(P_PRE, h, full))
		for (unsigned i = 0; i < PRESETS; i++) {
			bool on = (int)i == now, has = pre_khz(i) != 0;
			uint16_t bg = on ? COLOR_ACCENT : has ? COLOR_FAINT : COLOR_BG;
			char c[2] = { (char)('1' + i), 0 };

			ST7735S_FillRect((uint8_t)(1u + 14u * i), 102, 13, 12, bg);
			UI_PrintString(c, (uint8_t)(5u + 14u * i), 104, has ? COLOR_TEXT : COLOR_FAINT, bg, 1);
		}
	if (changed(P_BOTTOM, sum_str((uint16_t)(1u + s_f.bottom_warn), s_f.bottom), full))
		UI_PrintPadded(s_f.bottom, 2, 118, s_f.bottom_warn ? COLOR_WARN : COLOR_DIM, COLOR_BG, 21);
}
#endif

#if UI_LANGUAGE == 9
static void draw_list(bool full)
{
	int now = pre_now();
	unsigned top = s_sel > 7u ? (unsigned)(s_sel - 7u) : 0u;
	static uint32_t s_sig;                   /* what the list last showed: a tick that changes nothing
	                                          * must not repaint, or the page flickers once a second */
	uint32_t sig = (uint32_t)top | (uint32_t)s_sel << 4 | (uint32_t)(now + 1) << 8;

	sig ^= s_khz * 2654435761u;
	sig ^= (s_del ? 1u : 0u) << 20 ^ (s_msg_ms ? 1u : 0u) << 21;
	for (unsigned i = 0; i < PRESETS; i++) {
		for (unsigned c = 0; c < sizeof s_pre[i].name && s_pre[i].name[c]; c++)
			sig = sig * 31u + (uint32_t)(uint8_t)s_pre[i].name[c];
		sig = sig * 31u + (uint32_t)pre_khz(i);
	}
	if (!full && sig == s_sig)
		return;
	s_sig = sig;

	if (full)
		ST7735S_FillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, COLOR_BG);
	UI_TitleBar(TR_PRESETS, s_f.freq);       /* fills its own 14 px bar */
	for (unsigned r = 0; r < 8u; r++) {
		unsigned i = top + r;
		uint16_t bg;
		uint8_t y = (uint8_t)(14u + 12u * r);   /* row 13 stays empty, as under the app list's title */
		char t[16];

		if (i >= PRESETS)
			break;
		bg = (int)i == s_sel ? COLOR_ACCENT : COLOR_BG;
		ST7735S_FillRect(0, y, LCD_WIDTH, 12, bg);
		t[0] = (char)('1' + i);
		t[1] = 0;
#if UI_LANGUAGE == 9               /* same 12 px face, but the station name is padded so a short one
                                          * wipes the longer one it replaces */
		UI_PrintString(t, 4, y, (int)i == s_sel ? COLOR_TEXT : COLOR_DIM, bg, 1);
		if (!pre_khz(i)) {
			UI_PrintString("-", 20, y, (int)i == s_sel ? COLOR_TEXT : COLOR_FAINT, bg, 1);
			ST7735S_FillRect(118, (uint8_t)(y + 4u), 5, 5, bg);
			continue;
		}
		put_mhz(t, pre_khz(i) / 100u);
		UI_PrintString(t, (uint8_t)(48u - 6u * FONT_Length(t)), y, COLOR_TEXT, bg, 1);
		copy(t, s_pre[i].name, sizeof s_pre[i].name + 1u);
		UI_PrintPadded(t, 58, y, (int)i == s_sel ? COLOR_TEXT : COLOR_INFO, bg, 10);
		if ((int)i == now)
			ST7735S_FillRect(118, (uint8_t)(y + 4u), 5, 5, COLOR_RX);
		else
			ST7735S_FillRect(118, (uint8_t)(y + 4u), 5, 5, bg);
#else
		UI_PrintString(t, 4, y, (int)i == s_sel ? COLOR_TEXT : COLOR_DIM, bg, 1);
		if (!pre_khz(i)) {
			UI_PrintString("-", 18, y, (int)i == s_sel ? COLOR_TEXT : COLOR_FAINT, bg, 1);
			continue;
		}
		put_mhz(t, pre_khz(i) / 100u);
		UI_PrintString(t, (uint8_t)(48u - 6u * FONT_Length(t)), y, COLOR_TEXT, bg, 1);
		copy(t, s_pre[i].name, sizeof s_pre[i].name + 1u);
		UI_PrintString(t, 58, y, (int)i == s_sel ? COLOR_TEXT : COLOR_INFO, bg, 1);
		if ((int)i == now)
			ST7735S_FillRect(118, (uint8_t)(y + 4u), 5, 5, COLOR_RX);
		else
			ST7735S_FillRect(118, (uint8_t)(y + 4u), 5, 5, bg);
#endif
	}
	{
		bool msg = s_msg_ms != 0;
		const char *t = s_del ? TR_PRESET_CLEAR : msg ? s_f.bottom : pre_khz(s_sel) ? TR_PRESET_KEYS : TR_PRESET_EMPTY;
		bool warn = s_del || (msg && s_f.bottom_warn);

#if UI_LANGUAGE == 9
		UI_PrintPadded(t, 2, 114, warn ? COLOR_WARN : COLOR_DIM, COLOR_BG, 21);
#else
		UI_PrintPadded(t, 2, 111, warn ? COLOR_WARN : COLOR_DIM, COLOR_BG, 21);
#endif
	}
}
#else
static void draw_list(bool full)
{
	int now = pre_now();

	if (full) {
		ST7735S_FillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, COLOR_BG);
		UI_TitleBar(TR_PRESETS, s_f.freq);
	}
	for (unsigned i = 0; i < PRESETS; i++) {
		uint16_t bg = i == s_sel ? COLOR_ACCENT : COLOR_BG;
		uint32_t f = pre_khz(i);
		uint8_t y = (uint8_t)(13u + 11u * i);
		char t[16];
		char *p = t;

		if (!full && (s_shown[P_TITLE] == s_sel + 1u || (i != s_sel && s_shown[P_TITLE] != i + 1u)))
			continue;                    /* only the row the bar has left, and the one it is on */
		ST7735S_FillRect(0, y, LCD_WIDTH, 11, bg);
		*p++ = (char)('1' + i);
		*p = 0;
		UI_PrintString(t, 4, (uint8_t)(y + 2u), i == s_sel ? COLOR_TEXT : COLOR_DIM, bg, 1);
		if (!f) {
			UI_PrintString("-", 18, (uint8_t)(y + 2u), i == s_sel ? COLOR_TEXT : COLOR_FAINT, bg, 1);
			continue;
		}
		put_mhz(t, f / 100u);
		UI_PrintString(t, (uint8_t)(48u - 6u * FONT_Length(t)), (uint8_t)(y + 2u), COLOR_TEXT, bg, 1);
		copy(t, s_pre[i].name, sizeof s_pre[i].name + 1u);
		UI_PrintString(t, 58, (uint8_t)(y + 2u), i == s_sel ? COLOR_TEXT : COLOR_INFO, bg, 1);
		if ((int)i == now)               /* this one is playing */
			ST7735S_FillRect(118, (uint8_t)(y + 3u), 5, 5, COLOR_RX);
	}
	s_shown[P_TITLE] = (uint16_t)(s_sel + 1u);
	{
		bool msg = s_msg_ms != 0;
		const char *t = s_del ? TR_PRESET_CLEAR : msg ? s_f.bottom : pre_khz(s_sel) ? TR_PRESET_KEYS : TR_PRESET_EMPTY;
		bool warn = s_del || (msg && s_f.bottom_warn);

		if (changed(P_BOTTOM, sum_str((uint16_t)(1u + warn), t), full))
			UI_PrintPadded(t, 2, 118, warn ? COLOR_WARN : COLOR_DIM, COLOR_BG, 21);
	}
}
#endif

static void draw(bool full)
{
	if (s_view == V_RDS)
		rds_page(full);
	else if (s_view == V_LIST)
		draw_list(full);
	else
		draw_main(full);
}

static void tune(uint32_t khz)
{
	s_f.ps[0] = s_f.rt[0] = 0;
	s_rt_len = s_rt_off = 0;
	if (khz < FMRX_MIN_KHZ)
		khz = FMRX_MAX_KHZ;
	else if (khz > FMRX_MAX_KHZ)
		khz = FMRX_MIN_KHZ;
	s_khz = khz;
	freq_text();
	draw(false);              /* the new number first: tuning takes a moment */
#if APP_FMTX_ENABLE
	if (s_tx) {
		if (khz < FMTX_MIN_KHZ || khz > FMTX_MAX_KHZ) {
			s_khz = khz < FMTX_MIN_KHZ ? FMTX_MAX_KHZ : FMTX_MIN_KHZ;
			freq_text();
		}
		(void)FMTX_Tune(s_khz);
		return;
	}
#endif
	(void)FMRX_Tune(khz);
}

/* digits: "1015" -> 101.5 MHz, "885" -> 88.5 MHz */
static void typed_tune(void)
{
	uint32_t v = s_typed_v, khz;

	s_typed = 0;
	if (v >= 640u && v <= 1080u)
		khz = v * 100u;
	else if (v >= 64u && v <= 108u)
		khz = v * 1000u;
	else {
		say(TR_64_108_MHZ_ONLY, true);
		return;
	}
	hint();
	tune(khz);
}

static void pre_play(unsigned i)
{
	s_seek = false;
	s_msg_ms = 0;
	s_sel = (uint8_t)i;
	hint();
	tune(pre_khz(i));
}

static void pre_key(KEY_Code_t k, int d)     /* a key in the list of presets */
{
	bool again = s_del == s_sel + 1u, all = false;

	s_del = 0;
	s_msg_ms = 0;
	if (k == KEY_ACT_EXIT) {
		s_view = V_MAIN;
		all = true;
		hint();
	} else if (k == KEY_ACT_UP)
		s_sel = (uint8_t)(s_sel ? s_sel - 1u : PRESETS - 1u);
	else if (k == KEY_ACT_DOWN)
		s_sel = (uint8_t)(s_sel + 1u < PRESETS ? s_sel + 1u : 0u);
	else if (d == 0) {                   /* 0, and 0 again: gone */
		if (again) {
			pre_set(s_sel, false);
			all = true;
		} else if (pre_khz(s_sel))
			s_del = (uint8_t)(s_sel + 1u);
	} else if (d > 0 || (k == KEY_ACT_MENU && pre_khz(s_sel))) {
		unsigned i = d > 0 ? (unsigned)d - 1u : s_sel;
		s_sel = (uint8_t)i;
		if (pre_khz(i)) {
			s_view = V_MAIN;
			draw(true);
			pre_play(i);
			draw(false);
			return;
		}
	} else if (k == KEY_ACT_MENU || k == KEY_EQUALS) {
		pre_set(s_sel, true);
		all = true;
	}
	draw(all);
}

#if UI_LANGUAGE == 9
static void diag(void) { s_diag_pitch = 9; FMDIAG_Live(s_f.diag); }

static void last_try(void) { s_diag_pitch = 9; FMDIAG_Last(s_f.diag); }
#else
static void diag(void) { FMDIAG_Live(s_f.diag); }

static void last_try(void) { FMDIAG_Last(s_f.diag); }
#endif

static void start(uint32_t mode)
{
	s_mode = mode;
	s_started = true;
#if UI_LANGUAGE == 9
	s_f.bottom = TR_STARTING;
#else
	copy(s_f.bottom, TR_STARTING, sizeof s_f.bottom);
#endif
	draw(false);
	FMRX_SetVolume(s_vol);
	s_ok = FMDIAG_Open(s_khz, mode);
	diag();
	if (!s_ok)
		say(FMRX_TooFast() ? TR_FM_CLOCK_WRONG_OFF : TR_FM_DID_NOT_START, true);
	else if (!(mode & FMRX_RX))
#if UI_LANGUAGE == 9
		s_f.bottom = TR_1KHZ_TONE_VOL_F_UP;
#else
		copy(s_f.bottom, TR_1KHZ_TONE_VOL_F_UP, sizeof s_f.bottom);
#endif
	else
		hint();
	draw(false);
}

#if APP_FMTX_ENABLE
#define TX_LIMIT_S 900u                  /* on air at most 15 minutes, then back to listening */
static uint8_t  s_tx_pwr, s_tx_what = FMTX_TONE;
static uint16_t s_tx_s, s_tx_ms;
static uint16_t s_mo_ms;                 /* Morse: time left in this element */
static uint8_t  s_mo_ch, s_mo_el;        /* the character, the element in it */
static bool     s_mo_on;
static const char MORSE_TEXT[] = TR_VVV_DE_OPEN_UV5R_MINI;
#define DOT_MS 80u                       /* 15 words a minute */
/* letters and digits as dots (1) and dashes (3), most significant first, ended by a 1 bit above them */
static uint8_t morse_code(char c)
{
	static const uint8_t L[26] = { 0x06, 0x11, 0x15, 0x09, 0x02, 0x14, 0x0B, 0x10, 0x04, 0x1E, 0x0D, 0x12, 0x07,
		0x05, 0x0F, 0x16, 0x1B, 0x0A, 0x08, 0x03, 0x0C, 0x18, 0x0E, 0x19, 0x1D, 0x13 };
	static const uint8_t D[10] = { 0x3F, 0x2F, 0x27, 0x23, 0x21, 0x20, 0x30, 0x38, 0x3C, 0x3E };
	if (c >= 'A' && c <= 'Z')
		return L[c - 'A'];
	if (c >= '0' && c <= '9')
		return D[c - '0'];
	return 0;                            /* a space */
}
static uint8_t code_len(uint8_t c) { uint8_t n = 0; while (c > 1u) { c >>= 1; n++; } return n; }

static void morse_tick(void)
{
	if (s_mo_ms > APP_TICK_MS) {
		s_mo_ms = (uint16_t)(s_mo_ms - APP_TICK_MS);
		return;
	}
	if (s_mo_on) {                       /* an element ends: a gap of one dot, or three at the character's end */
		uint8_t c = morse_code(MORSE_TEXT[s_mo_ch]);
		s_mo_on = false;
		FMTX_Key(false);
		if (++s_mo_el >= code_len(c)) {
			s_mo_el = 0;
			s_mo_ch = (uint8_t)((s_mo_ch + 1u) % (sizeof MORSE_TEXT - 1u));
			s_mo_ms = 3u * DOT_MS;
		} else
			s_mo_ms = DOT_MS;
		return;
	}
	uint8_t c = morse_code(MORSE_TEXT[s_mo_ch]);
	if (!c) {                            /* a space: seven dots in all (three already) */
		s_mo_ch = (uint8_t)((s_mo_ch + 1u) % (sizeof MORSE_TEXT - 1u));
		s_mo_ms = 4u * DOT_MS;
		return;
	}
	uint8_t n = code_len(c);
	bool dash = (c >> (n - 1u - s_mo_el)) & 1u;
	s_mo_on = true;
	FMTX_Key(true);
	s_mo_ms = (uint16_t)((dash ? 3u : 1u) * DOT_MS);
}

#if UI_LANGUAGE == 9
static void tx_text(void)
{
	static const char *const WHAT[] = { TR_CARRIER, TR_1KHZ_TONE, TR_MORSE_ID };
	char *p = s_f.diag[0];
	p = APPS_PutInt((char *)copy_to(p, TR_ON_AIR_PWR), s_tx_pwr);
	*p = 0;
	/* A Chinese line is 12 px tall, so three of them cannot sit 9 px apart in the 74..101 band: the mode, the rate
	 * and the time on air share the second line, and the third one stays empty. */
	p = (char *)copy_to(s_f.diag[1], WHAT[s_tx_what]);
	*p++ = ' ';
	p = APPS_PutInt(p, (int)FMTX_RateHz());
	*p++ = 'T';
	p = APPS_PutInt(p, s_tx_s);
	*p = 0;
	s_f.diag[2][0] = 0;
	s_diag_pitch = 15;
	copy(s_f.bottom, TR_0_RX_SOUND_PWR, sizeof s_f.bottom);
	s_f.bottom_warn = true;
	s_f.ps[0] = s_f.rt[0] = 0;
}
#else
static void tx_text(void)
{
	static const char *const WHAT[] = { TR_CARRIER, TR_1KHZ_TONE, TR_MORSE_ID };
	char *p = s_f.diag[0];
	p = APPS_PutInt((char *)copy_to(p, TR_ON_AIR_PWR), s_tx_pwr);
	*p = 0;
	copy(s_f.diag[1], WHAT[s_tx_what], sizeof s_f.diag[1]);
	p = (char *)copy_to(s_f.diag[2], TR_RATE);
	p = APPS_PutInt(p, (int)FMTX_RateHz());
	p = (char *)copy_to(p, "  T ");
	p = APPS_PutInt(p, s_tx_s);
	*p = 0;
	copy(s_f.bottom, TR_0_RX_SOUND_PWR, sizeof s_f.bottom);
	s_f.bottom_warn = true;
	s_f.ps[0] = s_f.rt[0] = 0;
}
#endif

static void tx_on(bool on)
{
	if (on) {
		if (s_khz < FMTX_MIN_KHZ || s_khz > FMTX_MAX_KHZ) {
			say(TR_TX_87_5_108_MHZ_ONLY, true);
			return;
		}
		FMRX_Close();
		s_ok = false;
		s_seek = false;
		s_view = V_MAIN;
		s_tx_s = s_tx_ms = 0;
		s_mo_ch = s_mo_el = 0;
		s_mo_ms = 0;
		s_mo_on = false;
		FMTX_SetAudio(s_tx_what, 1000);
		if (!FMTX_Open(s_khz, s_tx_pwr)) {
			say(TR_FM_TX_DID_NOT_START, true);
			start(FMRX_DAC | FMRX_RX | FMRX_FAST);
			return;
		}
		s_tx = true;
		tx_text();
		draw(true);
	} else {
		FMTX_Close();
		s_tx = false;
		for (int i = 0; i < 3; i++)
			s_f.diag[i][0] = 0;
		start(FMRX_DAC | FMRX_RX | FMRX_FAST);
		draw(true);
	}
}
#endif

static void level(void)
{
	int r = FMRX_Rssi();
	/* negative and dBm-like on a radio (strong stations -40 and -30 on one NRFB, 2026-12-15): -100 empty, -20 full,
	 * as the main screen's WFM bar (app.c); a positive reading keeps the old 0-60 scale */
	int l = r > 0 ? r * 100 / 60 : r < 0 ? (r + 100) * 100 / 80 : 0;   /* 0: no reading */
	s_f.level = (uint8_t)(l < 0 ? 0 : l > 100 ? 100 : l);
	s_f.stereo = FMRX_Stereo();
}

static void enter(void)
{
	if (APP_FmKhz() >= FMRX_MIN_KHZ && APP_FmKhz() <= FMRX_MAX_KHZ)
		s_khz = APP_FmKhz();             /* where it was last (saved with the settings) */
	if (APP_FmVolume() <= 15u)
		s_vol = APP_FmVolume();
	s_typed = 0;
	s_seek = false;
	s_ms = 0;
	s_msg_ms = 0;
	s_f = (UiFm_t){ 0 };
	s_f.vol = s_vol;
	s_ok = s_started = false;
	s_view = V_MAIN;
	s_name_to = s_del = 0;
	pre_load();
	freq_text();
	last_try();
#if UI_LANGUAGE == 9
	s_f.bottom = TR_STARTING;
#else
	copy(s_f.bottom, TR_STARTING, sizeof s_f.bottom);
#endif
	s_f.bottom_warn = true;
	draw(true);
	RADIO_ProbeBegin();                  /* the BK4819 quiet: no squelch, no audio */
}

static void leave(void)
{
	APP_SetFm(s_khz, s_vol);
	gSystemIdle = 0;
	SYSTEM_SetTicksPerSec(0);
#if APP_FMTX_ENABLE
	if (s_tx) {
		FMTX_Close();
		s_tx = false;
	}
#endif
	FMRX_Close();
	FMRX_BeepPrepare();                  /* the DAC back to the key beeps */
	RADIO_ProbeEnd();
}

static AppsResult_t key(KEY_Code_t k)
{
	int d = KEY_Digit(k);

	if (!s_started) {                    /* the start screen */
		if (k == KEY_ACT_EXIT)
			return APPS_EXIT;
		if (k == KEY_ACT_MENU)
			start(FMRX_DAC | FMRX_RX | FMRX_FAST);   /* the receiver needs 96 MHz (fmrx.h) */
		else if (k == KEY_1)
			start(FMRX_RX | FMRX_FAST);
		else if (k == KEY_2)
			start(FMRX_DAC);
		return APPS_STAY;
	}
#if APP_FMTX_ENABLE
	if (k == KEY_0 && !s_typed && s_view != V_LIST) {   /* transmit / listen; in the presets 0 deletes */
		tx_on(!s_tx);
		return APPS_STAY;
	}
	if (s_tx) {
		if (d >= 0 || (s_typed && (k == KEY_ACT_MENU || k == KEY_ACT_EXIT)) || k == KEY_ACT_UP || k == KEY_ACT_DOWN)
			;                            /* tuning, below */
		else if (k == KEY_ACT_EXIT)
			return APPS_EXIT;
		else {
			if (k == KEY_EQUALS) {
				s_tx_what = (uint8_t)((s_tx_what + 1u) % 3u);
				FMTX_SetAudio(s_tx_what, 0);
				FMTX_Key(false);
			} else if (k == KEY_STAR && s_tx_pwr > 0)
				s_tx_pwr--;
			else if (k == KEY_HASH && s_tx_pwr < FMTX_POWER_MAX)
				s_tx_pwr++;
			FMTX_SetPower(s_tx_pwr);
			tx_text();
			draw(false);
			return APPS_STAY;
		}
	}
#endif
	if (k == KEY_ACT_AB && (s_mode & FMRX_RX)) {   /* all of RDS, or the FM screen */
		s_view = s_view == V_RDS ? V_MAIN : V_RDS;
		draw(true);
		return APPS_STAY;
	}
	if (k == KEY_ACT_EXIT && s_view == V_RDS) {   /* from the RDS page back to the FM screen */
		s_view = V_MAIN;
		draw(true);
		return APPS_STAY;
	}
	if (s_view == V_LIST) {
		pre_key(k, d);
		return APPS_STAY;
	}
	if (s_ok && (s_mode & FMRX_RX) && !s_typed && !APP_FMTX_ON()) {
		int now = pre_now();

		if (k == KEY_ACT_MENU && s_view == V_MAIN) {   /* the presets, on the one that plays or the first free one */
			for (s_sel = 0; now < 0 && s_sel < PRESETS - 1u && pre_khz(s_sel); s_sel++)
				;
			if (now >= 0)
				s_sel = (uint8_t)now;
			s_seek = false;
			s_msg_ms = 0;
			s_del = 0;
			s_view = V_LIST;
			draw(true);
			return APPS_STAY;
		}
		if (k == KEY_ACT_VM) {               /* the next preset */
			for (unsigned n = 1; n <= PRESETS; n++) {
				unsigned i = (unsigned)(now + (int)n) % PRESETS;
				if (pre_khz(i)) {
					pre_play(i);
					draw(false);
					return APPS_STAY;
				}
			}
			say(TR_PRESET_NONE, false);
			draw(false);
			return APPS_STAY;
		}
	}
	if (!(s_mode & FMRX_RX) && d >= 0 && !APP_FMTX_ON())
		d = -1;                          /* tone test: no tuning */
	if (d >= 0) {
		s_seek = false;
		s_typed_v = s_typed ? s_typed_v * 10u + (uint32_t)d : (uint32_t)d;
		s_typed++;
		/* 4 digits from 100 MHz up ("1015"), 3 below ("885") */
		if (s_typed >= 4u || (s_typed == 3u && s_typed_v / 100u != 1u))
			typed_tune();
		else
			typed_text();
	} else if (s_typed && k == KEY_ACT_MENU)
		typed_tune();
	else if (s_typed && k == KEY_ACT_EXIT) {
		s_typed = 0;
		hint();
	} else if (k == KEY_ACT_EXIT)
		return APPS_EXIT;
	else if (k == KEY_ACT_UP || k == KEY_ACT_DOWN) {
		s_seek = false;
		tune(k == KEY_ACT_UP ? s_khz + FM_SEEK_STEP : s_khz - FM_SEEK_STEP);
		hint();
	} else if (k == KEY_EQUALS && (s_mode & FMRX_RX)) {
		s_seek = !s_seek;
		s_seek_first = true;
		s_seek_left = (FMRX_MAX_KHZ - FMRX_MIN_KHZ) / FM_SEEK_STEP + 1u;
		s_seek_from = s_khz;
		hint();
	} else if (k == KEY_STAR || k == KEY_HASH) {
		if (k == KEY_STAR && s_vol > 0)
			s_vol--;
		else if (k == KEY_HASH && s_vol < 15)
			s_vol++;
		s_f.vol = s_vol;
		FMRX_SetVolume(s_vol);
	}
	draw(false);
	return APPS_STAY;
}

/* RDS between ticks: the main loop's wait calls this over and over (driver/system.h gSystemIdle). Decoding more
 * often than every 10 ms decoded far more groups (Sean, 2026-11-27, when the ticks ran 9x fast by mistake). */
static bool s_rds_new;

static void idle_rds(void)
{
	if (s_ok && (s_mode & FMRX_RX) && RDS_Poll())
		s_rds_new = true;
}

static AppsResult_t tick(bool full)
{
	if (!s_started) {                    /* the receiver starts by itself on the first tick, after the screen is up
	                                      * (Sean, 2026-11-26: no key press to start it) */
		start(FMRX_DAC | FMRX_RX | FMRX_FAST);
		return APPS_STAY;
	}
#if APP_FMTX_ENABLE
	if (s_tx) {
		if (s_tx_what == FMTX_MORSE)
			morse_tick();
		if ((s_tx_ms = (uint16_t)(s_tx_ms + APP_TICK_MS)) >= 1000u) {
			s_tx_ms = 0;
			FMTX_Second();
			if (++s_tx_s >= TX_LIMIT_S) {
				tx_on(false);
				say(TR_TX_TIME_LIMIT, true);
				return APPS_STAY;
			}
			tx_text();
			draw(false);
		}
		if (s_msg_ms && (s_msg_ms = s_msg_ms > APP_TICK_MS ? (uint16_t)(s_msg_ms - APP_TICK_MS) : 0) == 0)
			tx_text();
		if (full)
			draw(true);
		return APPS_STAY;
	}
#endif
	if (s_ok && !(s_mode & FMRX_RX))
		FMRX_ToneFill();
	if (s_ok && s_seek && (s_mode & FMRX_RX)) {   /* one step a tick, stop on a station or after the whole band */
		bool wrap = s_khz + FM_SEEK_STEP > FMRX_MAX_KHZ;
		uint32_t f = wrap ? FMRX_MIN_KHZ : s_khz + FM_SEEK_STEP;
		uint32_t origin = wrap ? f : s_seek_first ? s_seek_from : 0u;

		s_seek_first = false;
		s_khz = f;
		freq_text();
		if (FMRX_Seek(f, origin) || f == s_seek_from || --s_seek_left == 0u) {
			s_seek = false;
			hint();
		}
		draw(false);
	}
	if (s_msg_ms && (s_msg_ms = s_msg_ms > APP_TICK_MS ? (uint16_t)(s_msg_ms - APP_TICK_MS) : 0) == 0)
		hint();
	if (s_ok)
		APP_SetFm(s_khz, s_vol);         /* saved once it stays put (app.c) */
	if (s_ok && (s_mode & FMRX_RX)) {    /* RDS: decode what the FM interrupt gathered; the text scrolls */
		bool redraw = false;
		gSystemIdle = idle_rds;
		BCAST_ClockCheck();             /* the timer's real rate (app/bcast.c) */
		if (RDS_Poll() || s_rds_new) {
			s_rds_new = false;
			rds_text();
			redraw = true;
		}
		if (s_rt_len > 21u && !AUDIO_On() && (s_rt_ms = (uint16_t)(s_rt_ms + APP_TICK_MS)) >= 400u) {
			s_rt_ms = 0;
			s_rt_off = (uint8_t)((s_rt_off + 1u) % (s_rt_len + 3u));
			rt_window();
			redraw = true;
		}
		if (redraw)
			draw(false);
	}
	if ((s_ms = (uint16_t)(s_ms + APP_TICK_MS)) >= 1000u) {
		s_ms = 0;
		diag();
		if (s_ok && !s_seek)
			level();
		pre_late_name();
		draw(false);
	}
	if (full)
		draw(true);
	return APPS_STAY;
}

/* The name stays ASCII: the monitor's "app" field and the web pages use it. The zh build shows TR_FM_RADIO instead
 * (app.c's app_label, taskman.c); its help is builtin_help() there, the Chinese words when the font pack is in. */
const AppDef_t APP_FM = { "FM RADIO", enter, key, tick, leave, false, false,
	TR_E(TR_UP_DN_TUNE_0_9_FREQUENCY_SEE) TR_E(TR_FM_HELP_PRESETS) APP_FMTX_HELP_E TR_E(TR_F_DN_VOLUME_F_UP_VOLUME_A_B), 0 };
#endif
