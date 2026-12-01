// CPU RX: whether the processor's FM broadcast receiver can be tuned straight to 800 MHz. Receive only.
// Its synthesizer (docs/RE-NOTES.md) is set by hand: VCO = 4 x N x LO, stock with N 9 to 15 and a VCO from 3685 MHz. Shown:
// CTL: the strongest broadcast station, its level tuned by the FM code and then by hand: the same if the hand does it right
// VCO: the MHz between which it locks; then, with each way (N / the LO's harmonic), the level on the typed frequency and how far that is
// above 300 kHz beside it; then the levels from 850 to 900 MHz in each way (phone masts send 869 to 894). Not part of the firmware.
#define APP_VERSION "1.0"
#include "app/userapp.h"
#include "bsp/ac695n.h"
#include "driver/system.h"
#include "platform/jl_sdk/fmrx.h"

#ifndef START_AT
#define START_AT 0u              // 10 Hz
#endif
#define R_CAP   REG32(0x1E1958u)     // bits 26-31: the low 6 bits of the capacitors' code
#define R_N     REG32(0x1E195Cu)     // bit 0: the code's highest; bits 7-10: N
#define R_RST   REG32(0x1E1960u)     // bit 14: 0 then 1 starts it again
#define R_INT   REG32(0x1E1968u)     // VCO / 48 MHz, bits 4-15
#define R_FRAC  REG32(0x1E196Cu)     // of 2^24
#define R_LOCK  REG32(0x1E1978u)     // bits 5-6: differ between the two ends of the capacitors if the VCO can reach
#define R_FMDIV REG32(0x1F1750u)     // the same two numbers for the demodulator
#define R_IF    REG32(0x1F1708u)     // bits 2-3: 3 1875 kHz, 1 2143, 2 1500

static const struct { uint8_t n, h; } WAY[] = { { 1, 1 }, { 6, 5 }, { 8, 7 }, { 10, 9 } };   // the last as stock's
#define WAYS   4u
#define SWEEPS 26u                   // 850 to 900 MHz, every 2
#define VLO    3000u
#define VSTEP  25u
#define VN     57u

static uint32_t s_f, s_next;
static uint16_t s_vlo, s_vhi, s_step, s_best;
static int16_t  s_lib, s_own, s_on[WAYS], s_off[WAYS];
static int8_t   s_lev[WAYS][SWEEPS];
static uint8_t  s_stage, s_row, s_digits, s_top, s_bad;   // s_bad: ways that did not lock, a bit each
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
	a = at(0);
	b = at(127);
	if (a == b)
		return false;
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
	(void)at((first + hi) / 2u);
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
	s_bad = s_top = 0;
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
		f = s_best * 1000u;
		for (k = 9; k < 15u && 4u * k * (f - 18750u) < 37500000u; k++)
			;
		s_own = tune(f, k, 1) ? (int16_t)level(50) : (int16_t)-999;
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
	case 5:                                               // 850 to 900 MHz
		w = s_step / SWEEPS;
		k = s_step % SWEEPS;
		if (tune((850u + 2u * k) * 10000u, WAY[w].n, WAY[w].h)) {
			l = level(20);
			s_lev[w][k] = (int8_t)(l < -127 ? -127 : l > 127 ? 127 : l);
		} else
			s_lev[w][k] = -128;
		next(SWEEPS * WAYS);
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
	} else if (k == KEY_ACT_DOWN && s_top < 5u + SWEEPS - 8u)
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
		o = PutInt(Put(o, "VCO "), s_vlo);
		PutInt(Put(o, " TO "), s_vhi);
	} else if (i < 2u + WAYS) {
		w = i - 2u;
		o = PutInt(Put(o, "N"), WAY[w].n);
		o = PutInt(Put(o, "/"), WAY[w].h);
		if (s_bad & 1u << w)
			Put(o, " NO LOCK");
		else if (s_f && s_stage > 4) {
			o = PutInt(Put(o, " "), s_on[w] / 2);
			PutInt(Put(o, " ABOVE "), (s_on[w] - s_off[w]) / 2);
		}
	} else if ((k = i - 2u - WAYS) < SWEEPS) {
		o = PutInt(o, (int)(850u + 2u * k));
		for (w = 0; w < WAYS; w++) {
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
