// CPU OOK: whether a cheap remote control (315, 390, 418, 433.92 MHz: a carrier switched on and off) is heard through the processor's FM
// receiver. Receive only. The receiver gives what the frequency does, not how strong it is: with no carrier that is loud hiss, with one it
// is quiet, so quiet is taken as on. It is tuned by hand as in cpurx_app.c, straight or on a harmonic of its oscillator (the "ways").
// Hold the remote's button: each way shows its highest level, how quiet it got (100: hiss) and the pulses of 0.1 to 1.5 ms counted. A way
// with pulses is kept; a code (PT2262, EV1527) is shown when one is made out. Not part of the firmware.
#define APP_VERSION "1.1"
#include "app/userapp.h"
#include "bsp/ac695n.h"
#include "driver/system.h"
#include "platform/jl_sdk/fmrx.h"
#include "radio/ook.c"

void *malloc(size_t n);
void free(void *p);

#define R_CAP   REG32(0x1E1958u)     // the synthesizer, as in cpurx_app.c (docs/RE-NOTES.md)
#define R_N     REG32(0x1E195Cu)
#define R_RST   REG32(0x1E1960u)
#define DETECT  (1u << 25 | 1u << 19)
#define R_INT   REG32(0x1E1968u)
#define R_FRAC  REG32(0x1E196Cu)
#define R_LOCK  REG32(0x1E1978u)
#define R_FMDIV REG32(0x1F1750u)
#define R_IF    REG32(0x1F1708u)
#define VCO_MIN 38400u               // well inside what it locks to, in 100 kHz
#define VCO_MAX 44000u

static const uint32_t PRESET[] = { 4339200u, 3150000u, 4180000u, 3900000u, 1624000u };   // 100 Hz; the last: weather, to try it with
#define PRESETS (sizeof PRESET / sizeof PRESET[0])
#define WAYS    8u
#define DWELL   900u

static struct { uint8_t n, h; bool mirror, dead; int16_t level; uint8_t quiet; uint16_t pulses; } s_w[WAYS];
static uint32_t  s_f, s_next, s_at, s_look;
static int32_t  *s_room;
static OokCode_t s_code;
static uint8_t   s_ways, s_way, s_row, s_digits, s_preset;
static bool      s_ok, s_tried, s_hold;
static char      s_typed[8];

// DETECTOR: hiss and quiet to durations
#define WIN     32u                  // samples: 53.3 us
#define MAX_D   560u
static struct {
	int32_t  last, *d;
	uint32_t acc, w1, w2, ref, clip, run, pulses, held;
	uint32_t hiss;                   // of every way: with a carrier all the time there is none to compare with
	uint32_t lowest;                 // how quiet, in percent of the hiss
	uint32_t now;
	volatile uint32_t n;
	uint16_t bin[10];                // how often a window was 0-9, 10-19 ... percent of the hiss
	uint8_t  k;
	bool     on;
	volatile bool full;
} s_d;

static void det_reset(int32_t *d)
{
	s_d.full = true;                 // the interrupt keeps off the list meanwhile
	s_d.d = d;
	s_d.n = 0;
	s_d.pulses = s_d.run = s_d.held = 0;
	s_d.ref = s_d.hiss;
	for (unsigned i = 0; i < 10u; i++)
		s_d.bin[i] = 0;
	s_d.lowest = 100;
	s_d.on = false;
	s_d.full = d == 0;
}

static void det_window(uint32_t w)
{
	uint32_t m = (w + s_d.w1 + s_d.w2) / 3u, p;

	s_d.w2 = s_d.w1;
	s_d.w1 = w;
	if (!s_d.ref)
		s_d.ref = m;
	// the hiss: the mean while it is not quiet. A carrier that stays long is one all the time
	if (!s_d.on || ++s_d.held > 4000u)
		s_d.ref = (uint32_t)((int32_t)s_d.ref + ((int32_t)(m - s_d.ref) >> 8));
	if (!s_d.on)
		s_d.held = 0;
	if (s_d.ref > s_d.hiss)
		s_d.hiss += (s_d.ref - s_d.hiss) / 512u + 1u;
	if (s_d.ref < s_d.hiss / 4u * 3u)
		s_d.ref = s_d.hiss / 4u * 3u;
	s_d.clip = s_d.ref / WIN * 2u + 1u;   // the clicks of hiss count for no more than twice its mean
	p = m / (s_d.ref / 100u + 1u);
	s_d.now = p;
	if (p < s_d.lowest)
		s_d.lowest = p;
	if (s_d.bin[p > 99u ? 9 : p / 10u] < 65535u)
		s_d.bin[p > 99u ? 9 : p / 10u]++;
	s_d.run++;
	if (s_d.on ? p > 58u : p < 42u) {
		int32_t us = (int32_t)(s_d.run * 160u / 3u);
		if (s_d.on && us >= 100 && us <= 1500)
			s_d.pulses++;
		if (!s_d.full && s_d.d) {
			s_d.d[s_d.n++] = s_d.on ? us : -us;
			if (s_d.n >= MAX_D)
				s_d.full = true;
		}
		s_d.on = !s_d.on;
		s_d.run = 0;
	}
}

static void det_feed(const volatile int32_t *x, uint32_t n)
{
	while (n--) {
		int32_t v = *x++;
		uint32_t a = (uint32_t)(v > s_d.last ? v - s_d.last : s_d.last - v) >> 4;

		s_d.last = v;
		s_d.acc += s_d.clip && a > s_d.clip ? s_d.clip : a;
		if (++s_d.k < WIN)
			continue;
		s_d.k = 0;
		det_window(s_d.acc);
		s_d.acc = 0;
	}
}
// DETECTOR END

static void tap(const volatile int32_t *x, uint32_t n, int16_t *out)
{
	det_feed(x, n);
	for (unsigned i = 0; i < 64u; i++)
		out[i] = 0;
}

static uint32_t at(uint32_t c)
{
	uint32_t v;

	R_CAP = (R_CAP & 0x03FFFFFFu) | (c & 63u) << 26;
	R_N = (R_N & ~1u) | c >> 6;
	R_RST &= ~0x4000u;
	SYSTEM_DelayMs(1);
	R_RST |= 0x4000u;
	SYSTEM_DelayMs(1);
	v = R_LOCK;
	v |= R_LOCK;
	v |= R_LOCK;
	return v >> 5 & 3u;
}

static bool vco_set(uint32_t f)      // 100 Hz
{
	uint32_t i = f / 480000u, r = f % 480000u, frac = r * 34u + r * 95u / 100u + r * 253u / 100000u, a, b, lo, hi, m, first;

	R_INT = (R_INT & 0xFFFF000Fu) | (i << 4 & 0xFFFFu);
	R_FRAC = (R_FRAC & 0xFF000000u) | (frac & 0xFFFFFFu);
	R_FMDIV = i << 24 | (frac & 0xFFFFFFu);
	R_RST |= DETECT;
	a = at(0);
	b = at(127);
	if (a == b) {
		R_RST &= ~DETECT;
		return false;
	}
	for (lo = 0, hi = 127; hi - lo > 1u; ) {
		m = (lo + hi) / 2u;
		if (at(m) == a)
			lo = m;
		else
			hi = m;
	}
	first = hi;
	for (lo = first - 1u, hi = 127; hi - lo > 1u; ) {
		m = (lo + hi) / 2u;
		if (at(m) == b)
			hi = m;
		else
			lo = m;
	}
	(void)at((first + hi) / 2u);
	R_RST &= ~DETECT;
	return true;
}

static uint32_t lo_of(bool mirror)                       // the LO times its harmonic, 100 Hz
{
	uint32_t m = R_IF >> 2 & 3u, i = m == 1u ? 21430u : m == 2u ? 15000u : 18750u;

	return mirror ? s_f + i : s_f - i;
}

static void find_ways(void)                               // with a VCO it can have: straight, then the 3rd and the 5th harmonic
{
	s_ways = s_way = 0;
	memset(s_w, 0, sizeof s_w);
	for (uint32_t h = 1; h <= 5u; h += 2u)
		for (uint32_t n = 15; n; n--) {
			uint32_t v = lo_of(false) / 1000u * 4u * n / h;
			if (v < VCO_MIN || v > VCO_MAX)
				continue;
			for (unsigned m = 0; m < 2u && s_ways < WAYS; m++) {
				s_w[s_ways].n = (uint8_t)n;
				s_w[s_ways].h = (uint8_t)h;
				s_w[s_ways].level = -999;
				s_w[s_ways].quiet = 100;
				s_w[s_ways++].mirror = m;
			}
			break;                                        // one N for each harmonic
		}
}

static void tune(void)
{
	uint32_t lo, n = s_w[s_way].n, h = s_w[s_way].h;

	FMRX_Tap(0);
	lo = lo_of(s_w[s_way].mirror);
	R_N = (R_N & ~0x780u) | n << 7;
	s_w[s_way].dead = !vco_set(lo / h * 4u * n + lo % h * 4u * n / h);
	SYSTEM_DelayMs(20);
	det_reset(s_room);
	FMRX_Tap(tap);
	s_at = SYSTEM_Ms();
}

static void note(void)                                    // what this way has shown
{
	int l = FMRX_Rssi();

	if (SYSTEM_Ms() - s_at < 100u || s_w[s_way].dead)     // settling
		return;
	if (l > s_w[s_way].level)
		s_w[s_way].level = (int16_t)l;
	if (s_d.lowest < s_w[s_way].quiet)
		s_w[s_way].quiet = (uint8_t)s_d.lowest;
}

static void start(void)                                   // on s_f
{
	if (!s_ok)
		return;
	memset(&s_code, 0, sizeof s_code);
	s_hold = false;
	find_ways();
	if (s_ways)
		tune();
}

static void enter(void)
{
	APP_HoldSaves(true);
	APP_OwnSide();
	RADIO_ProbeBegin();                                   // the BK4819 quiet
	s_f = PRESET[0];
}

static void leave(void)
{
	FMRX_Tap(0);
	det_reset(0);
	free(s_room);
	FMRX_Close();
	FMRX_BeepPrepare();
	RADIO_ProbeEnd();
	APP_HoldSaves(false);
}

static AppsResult_t key(KEY_Code_t k)
{
	int d = KEY_Digit(k);

	s_next = 0;
	if (d >= 0) {
		if (s_digits < 7) {
			s_typed[s_digits++] = (char)('0' + d);
			s_typed[s_digits] = 0;
		}
	} else if (k == KEY_ACT_EXIT) {
		if (!s_digits)
			return APPS_EXIT;
		s_digits = 0;
	} else if (k == KEY_ACT_MENU) {
		if (s_digits) {
			s_f = 0;
			for (int i = 0; i < 7; i++)
				s_f = s_f * 10u + (i < s_digits ? (uint32_t)(s_typed[i] - '0') : 0u);
			s_digits = 0;
		} else {
			s_preset = (uint8_t)((s_preset + 1u) % PRESETS);
			s_f = PRESET[s_preset];
		}
		start();
	} else if ((k == KEY_ACT_UP || k == KEY_ACT_DOWN) && s_ok && s_ways) {
		s_hold = true;
		s_way = (uint8_t)((s_way + s_ways + (k == KEY_ACT_UP ? 1u : 0u) - (k == KEY_ACT_DOWN ? 1u : 0u)) % s_ways);
		tune();
	}
	return APPS_STAY;
}

static char *hex(char *o, uint32_t v, int digits)
{
	for (int i = 4 * digits - 4; i >= 0; i -= 4)
		*o++ = "0123456789ABCDEF"[v >> i & 15u];
	*o = 0;
	return o;
}

static void row(uint8_t r)
{
	char b[40], *o = b;
	uint16_t color = COLOR_DIM;

	b[0] = 0;
	if (r == 0) {
		color = COLOR_ACCENT;
		if (s_digits)
			Put(Put(o, s_typed), "_  MENU");
		else if (!s_tried)
			Put(o, "STARTING FM");
		else if (!s_ok)
			Put(o, "FM DID NOT START");
		else {
			o = PutInt(o, (int)(s_f / 10000u));
			*o++ = '.';
			for (uint32_t k = 1000, f = s_f % 10000u; k; k /= 10)
				*o++ = (char)('0' + f / k % 10u);
			Put(o, s_hold ? "  HOLD" : "  TRYING");
		}
	} else if (!s_ok)
		;
	else if (r == 1)
		Put(o, "WAY    LVL  QUIET  N");
	else if (r < 2u + s_ways && r < 8u) {
		unsigned w = r - 2u;
		o = PutInt(Put(o, "N"), s_w[w].n);
		o = PutInt(Put(o, "/"), s_w[w].h);
		o = Put(o, s_w[w].mirror ? "+ " : "- ");
		if (s_w[w].dead)
			Put(o, "NO LOCK");
		else if (s_w[w].level > -999) {
			o = PutInt(o, s_w[w].level);
			o = PutInt(Put(o, "  "), s_w[w].quiet);
			PutInt(Put(o, "  "), s_w[w].pulses);
		}
		color = w == s_way ? COLOR_RX : COLOR_DIM;
	} else if (r == 8 && s_code.ok) {
		color = COLOR_RX;
		o = hex(Put(o, "CODE "), s_code.key, 6);
		o = PutInt(Put(o, " X"), s_code.frames);
		PutInt(Put(o, " TE"), s_code.te);
	} else if (r == 8) {                                  // how the windows spread over 0-9, 10-19 ... percent of the hiss: 0 none, 9 all
		uint32_t t = 0;
		for (unsigned i = 0; i < 10u; i++)
			t += s_d.bin[i];
		o = Put(o, "0-99 ");
		for (unsigned i = 0; i < 10u; i++)
			*o++ = (char)(s_d.bin[i] ? '1' + s_d.bin[i] * 8u / t : '0');
		*o = 0;
	} else if (r == 9) {
		o = PutInt(Put(o, "HISS "), (int)(s_d.ref / 1000u));
		PutInt(Put(o, "K NOW "), (int)s_d.now);
	}
	Print(r, b, color);
}

static void decode(void)
{
	OokCode_t c;

	s_d.full = true;
	OOK_Princeton(s_room, s_d.n, &c);
	if (c.ok)
		s_code = c;
	s_d.n = 0;
	s_d.full = false;
}

static AppsResult_t tick(bool full)
{
	if (full) {
		Clear("CPU OOK", "RX ONLY");
		s_next = 0;
	}
	if (s_row < 10)
		row(s_row++);
	else if (!s_tried) {                                  // the screen says what it is doing first
		s_tried = true;
		FMRX_SetVolume(0);
		s_ok = FMRX_Open(98000, FMRX_DAC | FMRX_RX | FMRX_FAST);
		s_room = s_ok ? malloc(MAX_D * sizeof s_room[0]) : 0;
		if (!s_room)
			s_ok = false;
		start();
		s_row = 0;
	} else if (gAppsUptimeMs >= s_next) {
		s_next = gAppsUptimeMs + 400u;
		s_row = 0;
	}
	if (s_ok && s_ways) {
		uint32_t now = SYSTEM_Ms();
		note();
		if (now - s_look > 1000u || s_d.full) {
			s_look = now;
			if (s_d.n > 48u)
				decode();
			else if (s_d.full)
				s_d.full = false;
		}
		if (now - s_at > DWELL) {
			if (s_d.pulses > 40u && !s_hold)              // something here: stay
				s_hold = true;
			if (s_d.pulses > s_w[s_way].pulses)
				s_w[s_way].pulses = (uint16_t)(s_d.pulses > 999u ? 999u : s_d.pulses);
			if (!s_hold) {
				s_way = (uint8_t)((s_way + 1u) % s_ways);
				tune();
			}
		}
	}
	return APPS_STAY;
}

USER_APP_RX("CPU OOK", enter, key, tick, leave, "HOLD THE REMOTE KEY\n0-9   FREQUENCY, MENU\nMENU  NEXT PRESET\nUP/DN STAY ON A WAY\nEXIT  LEAVE");
