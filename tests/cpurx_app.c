// CPU RX: whether the processor's FM broadcast receiver can be tuned straight to 800 MHz. Receive only.
// Its synthesizer (docs/RE-NOTES.md) is set by hand: VCO = 4 x N x LO, stock with N 9 to 15 and a VCO from 3685 MHz. Shown:
// CTL: the strongest broadcast station, its level tuned by the FM code and then by hand: the same if the hand does it right
// VCO: the MHz between which it locks. Then, with each way (N / the LO's harmonic), the level on the typed frequency and how far that
// is above 300 kHz beside it. Then four sweeps, side by side (SWEEP below). Not part of the firmware.
#define APP_VERSION "1.2"
#include "app/userapp.h"
#include "bsp/ac695n.h"
#include "driver/system.h"
#include "platform/jl_sdk/fmrx.h"

#ifndef START_AT
#define START_AT 0u              // 10 Hz
#endif
#define R_CAP   REG32(0x1E1958u)     // bits 26-31: the low 6 bits of the capacitors' code
#define R_N     REG32(0x1E195Cu)     // bit 0: the code's highest; bits 7-10: N
#define R_RST   REG32(0x1E1960u)     // bit 14: 0 then 1 starts it again; bits 25 and 19: the lock detector, which the FM code leaves off
#define DETECT  (1u << 25 | 1u << 19)
#define R_INT   REG32(0x1E1968u)     // VCO / 48 MHz, bits 4-15
#define R_FRAC  REG32(0x1E196Cu)     // of 2^24
#define R_LOCK  REG32(0x1E1978u)     // bits 5-6: differ between the two ends of the capacitors if the VCO can reach
#define R_FMDIV REG32(0x1F1750u)     // the same two numbers for the demodulator
#define R_IF    REG32(0x1F1708u)     // bits 2-3: 3 1875 kHz, 1 2143, 2 1500

static const struct { uint8_t n, h; } WAY[] = { { 4, 3 }, { 11, 9 } };
static const struct { uint32_t f, step; uint8_t n, h; } SWEEP[] = {   // 100 Hz; what is there to be heard:
	{ 8500000u, 20000u, 4, 3 },          // 850 to 900 MHz: phone masts from 869 to 894
	{ 1619000u, 1000u, 6, 1 },           // 161.9 to 164.4: a weather station between 162.4 and 162.55
	{ 4820000u, 26000u, 2, 1 },          // 482 to 547: television, 6 MHz wide
	{ 1920000u, 10000u, 5, 1 },          // 192 to 217: television
};
#define WAYS   2u
#define COLS   4u
#define SWEEPS 26u
#define VLO    3700u
#define VSTEP  25u
#define VN     57u

static uint32_t s_f, s_next;
static uint16_t s_vlo, s_vhi, s_step, s_best;
static int16_t  s_lib, s_own, s_on[WAYS], s_off[WAYS];
static int8_t   s_lev[COLS][SWEEPS];
static uint8_t  s_stage, s_row, s_digits, s_top, s_bad;   // s_bad: ways that did not lock, a bit each
static uint8_t  s_a, s_code, s_mid, s_lcode, s_ocode, s_ln, s_ca;   // lock bits at both ends, code found; of the FM code and by hand
static bool     s_ok, s_tried;
static char     s_typed[8];

static uint32_t at(uint32_t c)                            // the lock bits with this capacitor code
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

static bool vco_set(uint32_t f)                           // 100 Hz; false: neither end of the capacitors reaches it
{
	uint32_t i = f / 480000u, r = f % 480000u, frac = r * 34u + r * 95u / 100u + r * 253u / 100000u, a, b, lo, hi, m, first;

	R_INT = (R_INT & 0xFFFF000Fu) | (i << 4 & 0xFFFFu);
	R_FRAC = (R_FRAC & 0xFF000000u) | (frac & 0xFFFFFFu);
	R_FMDIV = i << 24 | (frac & 0xFFFFFFu);
	R_RST |= DETECT;
	a = at(0);
	b = at(127);
	s_a = (uint8_t)(a << 4 | b);
	if (a == b) {
		R_RST &= ~DETECT;
		return false;
	}
	for (lo = 0, hi = 127; hi - lo > 1u; ) {              // the first code that is not as code 0
		m = (lo + hi) / 2u;
		if (at(m) == a)
			lo = m;
		else
			hi = m;
	}
	first = hi;
	for (lo = first - 1u, hi = 127; hi - lo > 1u; ) {     // the first that is as code 127
		m = (lo + hi) / 2u;
		if (at(m) == b)
			hi = m;
		else
			lo = m;
	}
	s_code = (uint8_t)((first + hi) / 2u);
	s_mid = (uint8_t)at(s_code);
	R_RST &= ~DETECT;
	return true;
}

// tuned to f (100 Hz) with this N and harmonic; false: did not lock
static bool tune(uint32_t f, uint32_t n, uint32_t h)
{
	uint32_t m = R_IF >> 2 & 3u, i = m == 1u ? 21430u : m == 2u ? 15000u : 18750u, lo;

	lo = (h & 3u) == 3u ? f + i : f - i;                  // the 3rd, 7th ... are mirrored
	R_N = (R_N & ~0x780u) | n << 7;
	return vco_set(lo / h * 4u * n + lo % h * 4u * n / h);
}

static int level(uint32_t ms)
{
	int s = 0;

	SYSTEM_DelayMs(ms);
	for (unsigned i = 0; i < 8u; i++) {
		s += FMRX_Rssi();
		SYSTEM_DelayMs(2);
	}
	return s / 8;
}

static void enter(void)
{
	APP_HoldSaves(true);
	APP_OwnSide();
	RADIO_ProbeBegin();                                   // the BK4819 quiet
	s_f = START_AT;
}

static void leave(void)
{
	FMRX_Close();
	FMRX_BeepPrepare();
	RADIO_ProbeEnd();
	APP_HoldSaves(false);
}

static void begin(void)
{
	s_stage = 1;
	s_step = s_best = s_vlo = s_vhi = 0;
	s_bad = s_top = s_ocode = s_lcode = s_ln = s_ca = 0;
	s_lib = s_own = -999;
	memset(s_on, 0, sizeof s_on);
	memset(s_off, 0, sizeof s_off);
	memset(s_lev, 0, sizeof s_lev);
}

static void next(unsigned steps)                          // of this stage
{
	if (++s_step >= steps) {
		s_stage++;
		s_step = 0;
	}
}

static void work(void)                                    // one piece of it a turn
{
	uint32_t f, w, k;
	int l;

	switch (s_stage) {
	case 1:                                               // the strongest broadcast station
		(void)FMRX_Tune(88100u + 200u * s_step);
		l = level(20);
		if (l > s_lib) {
			s_lib = (int16_t)l;
			s_best = (uint16_t)(881u + 2u * s_step);
		}
		next(100);
		break;
	case 2:                                               // it again, then by hand
		(void)FMRX_Tune(s_best * 100u);
		s_lib = (int16_t)level(50);
		s_lcode = (uint8_t)(R_CAP >> 26 | (R_N & 1u) << 6);
		s_ln = R_N >> 7 & 15u;
		f = s_best * 1000u;
		k = s_ln;
		s_own = tune(f, k, 1) ? (int16_t)level(50) : (int16_t)-999;
		s_ocode = s_code;
		s_ca = s_a;
		next(1);
		break;
	case 3:                                               // how low and how high it locks
		k = VLO + VSTEP * s_step;
		if (vco_set(k * 10000u)) {
			if (!s_vlo)
				s_vlo = (uint16_t)k;
			s_vhi = (uint16_t)k;
		}
		next(VN);
		break;
	case 4:                                               // on the frequency and beside it
		w = s_step / 3u;
		k = s_step % 3u;
		if (s_f) {
			if (!tune(s_f / 10u - 3000u + 3000u * k, WAY[w].n, WAY[w].h))
				s_bad |= (uint8_t)(1u << w);
			l = level(30);
			if (k == 1u)
				s_on[w] = (int16_t)(2 * l);
			else
				s_off[w] = (int16_t)(s_off[w] + l);
		}
		next(3u * WAYS);
		break;
	case 5:                                               // the sweeps
		w = s_step / SWEEPS;
		k = s_step % SWEEPS;
		if (tune(SWEEP[w].f + SWEEP[w].step * k, SWEEP[w].n, SWEEP[w].h)) {
			l = level(20);
			s_lev[w][k] = (int8_t)(l < -127 ? -127 : l > 127 ? 127 : l);
		} else
			s_lev[w][k] = -128;
		next(SWEEPS * COLS);
		break;
	}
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
			for (int i = 0; i < 8; i++)
				s_f = s_f * 10u + (i < s_digits ? (uint32_t)(s_typed[i] - '0') : 0u);
			s_digits = 0;
		}
		if (s_ok)
			begin();
	} else if (k == KEY_ACT_DOWN && s_top < 6u + SWEEPS - 8u)
		s_top++;
	else if (k == KEY_ACT_UP && s_top)
		s_top--;
	return APPS_STAY;
}

static void row(uint8_t r)
{
	char b[40], *o = b;
	uint16_t color = COLOR_DIM;
	unsigned i = s_top + r - 1u, w, k;

	b[0] = 0;
	if (r == 0) {
		color = COLOR_ACCENT;
		if (s_digits)
			Put(Put(o, s_typed), "_  MENU");
		else if (!s_tried)
			Put(o, "STARTING FM");
		else if (!s_ok)
			Put(o, "FM DID NOT START");
		else if (s_stage == 6)
			Put(o, "DONE  MENU: AGAIN");
		else {
			o = PutInt(Put(o, "STEP "), s_stage);
			PutInt(Put(o, " OF 5  "), s_step);
		}
	} else if (!s_ok)
		;
	else if (i == 0) {
		o = PutInt(Put(o, "CTL "), s_best / 10);
		*o++ = '.';
		o = PutInt(o, s_best % 10);
		o = PutInt(Put(o, " "), s_lib);
		PutInt(Put(o, " "), s_own);
		color = s_stage > 2 && s_own - s_lib < 4 && s_lib - s_own < 4 ? COLOR_RX : COLOR_WARN;
	} else if (i == 1) {
		o = PutInt(Put(o, "N"), s_ln);
		o = PutInt(Put(o, " CODE "), s_lcode);
		o = PutInt(Put(o, " "), s_ocode);
		o = PutInt(Put(o, " L"), s_ca >> 4);
		o = PutInt(Put(o, "/"), s_ca & 15);
		PutInt(Put(o, "/"), s_mid);
	} else if (i == 2) {
		o = PutInt(Put(o, "VCO "), s_vlo);
		PutInt(Put(o, " TO "), s_vhi);
	} else if (i < 3u + WAYS) {
		w = i - 3u;
		o = PutInt(Put(o, "N"), WAY[w].n);
		o = PutInt(Put(o, "/"), WAY[w].h);
		if (s_bad & 1u << w)
			Put(o, " NO LOCK");
		else if (s_f && s_stage > 4) {
			o = PutInt(Put(o, " "), s_on[w] / 2);
			PutInt(Put(o, " ABOVE "), (s_on[w] - s_off[w]) / 2);
		}
	} else if ((k = i - 3u - WAYS) < SWEEPS) {
		o = PutInt(o, (int)k);
		for (w = 0; w < COLS; w++) {
			*o++ = ' ';
			if (s_lev[w][k] == -128)
				o = Put(o, "--");
			else
				o = PutInt(o, s_lev[w][k]);
		}
	}
	Print(r, b, color);
}

static AppsResult_t tick(bool full)
{
	if (full) {
		Clear("CPU RX", "RX ONLY");
		s_next = 0;
	}
	if (s_row < 10)
		row(s_row++);
	else if (!s_tried) {                                  // the screen says what it is doing first
		s_tried = true;
		FMRX_SetVolume(0);
		s_ok = FMRX_Open(98000, FMRX_DAC | FMRX_RX | FMRX_FAST);
		if (s_ok)
			begin();
		s_row = 0;
	} else if (gAppsUptimeMs >= s_next) {
		s_next = gAppsUptimeMs + 1000u;
		s_row = 0;
	}
	if (s_ok)
		work();
	return APPS_STAY;
}

USER_APP_RX("CPU RX", enter, key, tick, leave, "0-9   FREQUENCY, MENU\nMENU  START AGAIN\nUP/DN MORE\nCTL: 2 EQUAL LEVELS\nEXIT  LEAVE");
