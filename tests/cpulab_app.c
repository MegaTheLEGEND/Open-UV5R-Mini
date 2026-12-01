// CPU LAB: the processor's FM receiver driven from the PC, over the cable's remote control (tests/cpulab.py). Receive only.
// Its synthesizer is set by hand as in cpurx_app.c: VCO = 4 x N x LO. Commands ("!app ..."), numbers decimal, frequencies in 100 Hz:
//   i                      what it is, the IF (kHz), the uptime
//   f KHZ                  a broadcast station, tuned by the FM code: level and samples as below
//   t N VCO                that N and VCO: lock, capacitor code, then level, hiss, mean, spread
//   s N VCO STEP COUNT MS  the same for up to 24 VCOs, MS of settling each: lines of "lock:level:hiss:mean"
//   d COUNT                COUNT (up to 256) raw samples, about 600 000 a second
//   e MODE COUNT US       the level register COUNT (up to 64) times, US apart; MODE 1: its measurement started anew each time
//   r OFFSET, w OFFSET V  the FM block's own registers (0x1F1700 + OFFSET), hex: whether it can give more than demodulated FM. Only they
//                         can be written, and not the one that says where its samples go; nothing of the transmitter or the supplies
//   v VOL                  the sound on, 0 off (VOL 1 to 15): what is tuned, demodulated as broadcast
// Not part of the firmware.
#define APP_VERSION "1.1"
#include "app/userapp.h"
#include "app/monitor.h"
#include "bsp/ac695n.h"
#include "driver/system.h"
#include "platform/jl_sdk/fmrx.h"

#define R_CAP   REG32(0x1E1958u)     // docs/RE-NOTES.md
#define R_N     REG32(0x1E195Cu)
#define R_RST   REG32(0x1E1960u)
#define DETECT  (1u << 25 | 1u << 19)
#define R_INT   REG32(0x1E1968u)
#define R_FRAC  REG32(0x1E196Cu)
#define R_LOCK  REG32(0x1E1978u)
#define R_FMDIV REG32(0x1F1750u)
#define R_IF    REG32(0x1F1708u)

static uint32_t s_next, s_calls;
static uint8_t  s_row, s_code;
static bool     s_ok, s_tried;
static char     s_last[22];

#define DUMP 256u
static int32_t s_dump[DUMP / 4u];    // a quarter at a time
static volatile struct { int32_t last; uint32_t n, dx, abs; int64_t sum; uint32_t want, got; } s_m;

static void tap(const volatile int32_t *x, uint32_t n, int16_t *out)
{
	uint32_t dx = 0, ab = 0;
	int64_t  sum = 0;
	int32_t  last = s_m.last;

	for (uint32_t i = 0; i < n; i++) {
		int32_t v = x[i];
		dx += (uint32_t)(v > last ? v - last : last - v) >> 4;
		ab += (uint32_t)(v < 0 ? -v : v) >> 8;
		sum += v;
		last = v;
	}
	s_m.last = last;
	s_m.dx += dx / 16u;
	s_m.abs += ab;
	s_m.sum += sum;
	s_m.n += n;
	if (s_m.want && s_m.got == 0) {                       // a run of samples that follow each other
		for (uint32_t i = 0; i < DUMP / 4u; i++)
			s_dump[i] = x[i];
		s_m.got = 1;
	}
	for (unsigned i = 0; i < 64u; i++)
		out[i] = 0;
}

static void wait(uint32_t ms)
{
	if (ms)
		SYSTEM_DelayMs(ms);
}

static uint32_t at(uint32_t c)
{
	uint32_t v;

	R_CAP = (R_CAP & 0x03FFFFFFu) | (c & 63u) << 26;
	R_N = (R_N & ~1u) | c >> 6;
	R_RST &= ~0x4000u;
	SYSTEM_DelayUs(300);
	R_RST |= 0x4000u;
	SYSTEM_DelayUs(2500);
	v = R_LOCK;
	v |= R_LOCK;
	v |= R_LOCK;
	return v >> 5 & 3u;
}

static uint32_t vco_set(uint32_t f)                       // 100 Hz. The lock bits with the code it settled on, 9: neither end reaches it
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
		return 9;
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
	s_code = (uint8_t)((first + hi) / 2u);
	m = at(s_code);
	R_RST &= ~DETECT;
	return m;
}

static int level(void)
{
	return FMRX_Rssi();                                   // ten measurements of 2 ms
}

static void fresh(void)                                   // measure anew
{
	s_m.n = s_m.dx = s_m.abs = 0;
	s_m.sum = 0;
}

static const char *num(const char *s, uint32_t *v)
{
	while (*s == ' ')
		s++;
	*v = 0;
	while (*s >= '0' && *s <= '9')
		*v = *v * 10u + (uint32_t)(*s++ - '0');
	return s;
}

static const char *hexnum(const char *s, uint32_t *v)
{
	while (*s == ' ')
		s++;
	*v = 0;
	for (;; s++) {
		uint32_t d = *s >= '0' && *s <= '9' ? (uint32_t)(*s - '0') : *s >= 'A' && *s <= 'F' ? (uint32_t)(*s - 'A' + 10) : 99u;
		if (d > 15u)
			return s;
		*v = *v << 4 | d;
	}
}

static char *hex8(char *o, uint32_t v)
{
	for (int i = 28; i >= 0; i -= 4)
		*o++ = "0123456789ABCDEF"[v >> i & 15u];
	*o = 0;
	return o;
}

static char *put_point(char *o, uint32_t lock)
{
	uint32_t n = s_m.n ? s_m.n : 1u;

	o = PutInt(o, (int)lock);
	*o++ = ':';
	o = PutInt(o, level());
	*o++ = ':';
	o = PutInt(o, (int)(s_m.dx / (n / 512u + 1u)));       // the hiss
	*o++ = ':';
	o = PutInt(o, (int)(s_m.sum / (int64_t)n));
	*o++ = ':';
	o = PutInt(o, (int)((uint64_t)s_m.abs * 256u / n));
	*o = 0;
	return o;
}

static uint32_t tune(uint32_t n, uint32_t vco)
{
	R_N = (R_N & ~0x780u) | (n & 15u) << 7;
	return vco_set(vco);
}

static bool command(const char *s)
{
	char b[140], *o = b;
	uint32_t n, vco, step, cnt, ms, i;

	s_calls++;
	for (i = 0; i < sizeof s_last - 1u && s[i]; i++)
		s_last[i] = s[i];
	s_last[i] = 0;
	if (!s_ok)
		return false;
	switch (*s++) {
	case 'i':
		o = PutInt(Put(o, "@lab 1 if "), (R_IF >> 2 & 3u) == 1u ? 2143 : (R_IF >> 2 & 3u) == 2u ? 1500 : 1875);
		o = PutInt(Put(o, " n "), (int)(R_N >> 7 & 15u));
		PutInt(Put(o, " ms "), (int)SYSTEM_Ms());
		MON_Line(b);
		return true;
	case 'f':
		(void)num(s, &vco);
		i = FMRX_Tune(vco) ? 0u : 8u;
		wait(30);
		fresh();
		wait(10);
		o = Put(o, "@f ");
		put_point(o, i);
		MON_Line(b);
		return true;
	case 't':
		s = num(s, &n);
		(void)num(s, &vco);
		i = tune(n, vco);
		wait(20);
		fresh();
		wait(10);
		o = PutInt(Put(o, "@t code "), s_code);
		*o++ = ' ';
		put_point(o, i);
		MON_Line(b);
		return true;
	case 's':
		s = num(s, &n);
		s = num(s, &vco);
		s = num(s, &step);
		s = num(s, &cnt);
		(void)num(s, &ms);
		if (cnt > 24u || ms > 60u)
			return false;
		for (i = 0; i < cnt; i++) {
			uint32_t l = tune(n, vco + step * i);
			wait(ms);
			fresh();
			wait(3);
			if (!(i & 3u))
				o = Put(b, "@s ");
			o = put_point(o, l);
			*o++ = ' ';
			*o = 0;
			if ((i & 3u) == 3u || i + 1u == cnt)
				MON_Line(b);
		}
		return true;
	case 'd':
		(void)num(s, &cnt);
		for (uint32_t k = 0; k < (cnt > DUMP ? DUMP : cnt) / (DUMP / 4u); k++) {
			s_m.got = 0;
			s_m.want = 1;
			for (i = 0; i < 40u && !s_m.got; i++)
				SYSTEM_DelayMs(1);
			s_m.want = 0;
			if (!s_m.got)
				return false;
			for (i = 0; i < DUMP / 4u; i += 8u) {
				o = Put(b, "@d");
				for (unsigned j = 0; j < 8u; j++) {
					*o++ = ' ';
					o = PutInt(o, (int)s_dump[i + j]);
				}
				MON_Line(b);
			}
		}
		return true;
	case 'e':
		s = num(s, &n);
		s = num(s, &cnt);
		(void)num(s, &ms);
		if (cnt > DUMP / 4u || ms > 20000u)
			return false;
		for (i = 0; i < cnt; i++) {
			if (n) {
				R_IF &= ~0x10u;
				SYSTEM_DelayUs(40);
				R_IF |= 0x10u;
			}
			SYSTEM_DelayUs(ms);
			s_dump[i] = (int32_t)R_IF;
		}
		for (i = 0; i < cnt; i++) {
			if (!(i & 7u))
				o = Put(b, "@e");
			*o++ = ' ';
			o = hex8(o, (uint32_t)s_dump[i]);
			if ((i & 7u) == 7u || i + 1u == cnt)
				MON_Line(b);
		}
		return true;
	case 'r':
	case 'w':
		cnt = s[-1] == 'w';
		s = hexnum(s, &n);
		if (n > 0x1Cu || n & 3u)
			return false;
		if (cnt) {
			if (n == 4u)                              // where the samples go
				return false;
			(void)hexnum(s, &vco);
			REG32(0x1F1700u + n) = vco;
		}
		hex8(Put(b, "@r "), REG32(0x1F1700u + n));
		MON_Line(b);
		return true;
	case 'v':
		(void)num(s, &n);
		FMRX_SetVolume((uint8_t)(n > 15u ? 15u : n));
		FMRX_Tap(n ? 0 : tap);
		MON_Line("@v");
		return true;
	}
	return false;
}

static void enter(void)
{
	APP_HoldSaves(true);
	APP_OwnSide();
	RADIO_ProbeBegin();                                   // the BK4819 quiet
	gMonApp = command;
}

static void leave(void)
{
	gMonApp = 0;
	FMRX_Tap(0);
	FMRX_Close();
	FMRX_BeepPrepare();
	RADIO_ProbeEnd();
	APP_HoldSaves(false);
}

static AppsResult_t key(KEY_Code_t k)
{
	return k == KEY_ACT_EXIT ? APPS_EXIT : APPS_STAY;
}

static void row(uint8_t r)
{
	char b[40];

	b[0] = 0;
	if (r == 0)
		Put(b, !s_tried ? "STARTING FM" : s_ok ? "THE PC DRIVES THIS" : "FM DID NOT START");
	else if (r == 2)
		PutInt(Put(b, "COMMANDS "), (int)s_calls);
	else if (r == 3)
		Put(b, s_last);
	else if (r == 5)
		Put(b, "EXIT LEAVES");
	Print(r, b, r == 0 ? COLOR_ACCENT : COLOR_DIM);
}

static AppsResult_t tick(bool full)
{
	if (full) {
		Clear("CPU LAB", "RX ONLY");
		s_next = 0;
	}
	if (s_row < 10)
		row(s_row++);
	else if (!s_tried) {                                  // the screen says what it is doing first
		s_tried = true;
		FMRX_SetVolume(0);
		s_ok = FMRX_Open(98000, FMRX_DAC | FMRX_RX | FMRX_FAST);
		if (s_ok)
			FMRX_Tap(tap);
		s_row = 0;
	} else if (gAppsUptimeMs >= s_next) {
		s_next = gAppsUptimeMs + 500u;
		s_row = 0;
	}
	return APPS_STAY;
}

USER_APP_RX("CPU LAB", enter, key, tick, leave, "DRIVEN FROM THE PC\nOVER THE CABLE\nEXIT  LEAVE");
