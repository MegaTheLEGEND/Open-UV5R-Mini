// WIRE TEST: can the processor hear a tone of the radio chip on the receive-audio wire (docs/RX-WIRE.md)? If so, an app that needs the
// wire can say whether it is there. For each tone: the wire with the chip's tone generator silent, then with the tone on, and how much
// of exactly that tone is in each. The chip is set up as for its own beep (src/driver/bk4819.c, BK4819_Beep) but without REG_50's mute, which
// silences the tone too: REG_30 = 0x0302, no VCO and no PA bits, so nothing is transmitted. The speaker's amplifier is never turned on, and the app waits while the squelch has it on.
// Low tones first: the wire is before the capacitor to the speaker. The chip's highest tone is 6347 Hz. 1000 Hz is for comparison.
// Keys: MENU again, 0 the chip's audio filters on or off. On the cable: "@w HZ ON OFF" for each, in tenths of a converter step.
// Not part of the firmware.
#define APP_VERSION "0.3"
#include "app/userapp.h"
#include "app/monitor.h"
#include "driver/bk4819.h"

#define SETTLE 2400u                                     // samples: 100 ms for the chip and the capacitors
#define MEAN   1200u                                     // the last of them give the rest level
#define N      4800u                                     // 200 ms: whole cycles of every tone here (multiples of 5 Hz)
#define TONES  7

static const uint16_t HZ[TONES] = { 20, 35, 45, 90, 300, 1000, 6000 };   // none on the mains' 50 or 60 Hz or twice that
static const int16_t SINE[64] = {
	0, 3212, 6393, 9512, 12539, 15446, 18204, 20787, 23170, 25329, 27245, 28898, 30273, 31356, 32137, 32609,
	32767, 32609, 32137, 31356, 30273, 28898, 27245, 25329, 23170, 20787, 18204, 15446, 12539, 9512, 6393, 3212,
	0, -3212, -6393, -9512, -12539, -15446, -18204, -20787, -23170, -25329, -27245, -28898, -30273, -31356, -32137, -32609,
	-32767, -32609, -32137, -31356, -30273, -28898, -27245, -25329, -23170, -20787, -18204, -15446, -12539, -9512, -6393, -3212
};
static int64_t  s_i, s_q;
static int32_t  s_sum, s_mean;
static uint32_t s_phase, s_inc, s_start;
static volatile uint32_t s_n;
static int      s_on[TONES], s_off[TONES], s_rest;
static int      s_at;                                    // the next tone; TONES: done
static bool     s_flat = true, s_draw;
static const char *s_say;

static void tap(const int16_t *x, uint32_t n)            // in the sampler's interrupt
{
	for (; n; n--, x++) {
		if (s_n >= SETTLE + N)
			return;
		if (s_n >= SETTLE) {
			int32_t v = *x - s_mean;
			s_i += v * (int32_t)SINE[s_phase >> 26];
			s_q += v * (int32_t)SINE[(s_phase + 0x40000000u) >> 26];
			s_phase += s_inc;
		} else if (s_n >= SETTLE - MEAN) {
			s_sum += *x;
			if (s_n == SETTLE - 1u)
				s_mean = s_sum / (int32_t)MEAN;
		}
		s_n++;
	}
}

static uint32_t root(uint64_t v)
{
	uint64_t r = 0, b = 1ull << 40;

	for (; b; b >>= 2)
		if (v >= r + b) {
			v -= r + b;
			r = (r >> 1) + b;
		} else
			r >>= 1;
	return (uint32_t)r;
}

// how much of hz the wire has, in tenths of a converter step (its peak); -1: the sampler did not run
static int hear(uint32_t hz)
{
	int32_t i, q;

	s_i = s_q = 0;
	s_sum = s_mean = 0;
	s_phase = 0;
	s_inc = (uint32_t)(((uint64_t)hz << 32) / WIRE_RATE);
	s_n = 0;
	if (!WIRE_Start(tap))
		return -1;
	for (int ms = 0; ms < 500 && s_n < SETTLE + N; ms++)
		SYSTEM_DelayMs(1);
	WIRE_Stop();
	if (s_n < SETTLE + N)
		return -1;
	i = (int32_t)(s_i >> 11) / (int32_t)N;               // 16 times the sample's units, and those are 16 a converter step
	q = (int32_t)(s_q >> 11) / (int32_t)N;
	s_rest = 512 + s_mean / 16;
	return (int)(root((uint64_t)((int64_t)i * i + (int64_t)q * q)) * 20u / 256u);
}

static void wr(uint8_t r, uint16_t v) { BK4819_WriteRegister(r, v); }
static uint16_t rd(uint8_t r) { return BK4819_ReadRegister(r); }

static void one(int k)                                   // about 0.6 s
{
	static const uint8_t KEEP[] = { 0x2B, 0x47, 0x48, 0x71 };
	uint16_t keep[sizeof KEEP];
	uint32_t w = (uint32_t)HZ[k] * 10u + ((uint32_t)HZ[k] * 32444u + 50000u) / 100000u;   // BK4819_ToneWord
	char b[32];

	for (unsigned i = 0; i < sizeof KEEP; i++)
		keep[i] = rd(KEEP[i]);
	if (s_flat)
		wr(0x2B, (uint16_t)(keep[0] | 0x0707u));         // no high-pass, low-pass or emphasis, receive and transmit side
	wr(0x47, (uint16_t)((keep[1] & ~0x0F00u) | 0x0300u));   // the output: the tone
	wr(0x48, 0xB3BF);                                    // the output's gain, as stock starts with
	wr(0x70, 0);
	wr(0x71, (uint16_t)w);
	wr(0x30, 0);
	wr(0x30, 0x0302);
	s_off[k] = hear(HZ[k]);
	wr(0x70, 0x8000u | 32u << 8);
	s_on[k] = hear(HZ[k]);
	wr(0x70, 0);
	wr(0x30, 0);
	for (unsigned i = 0; i < sizeof KEEP; i++)
		wr(KEEP[i], keep[i]);
	RADIO_Apply();                                       // receive as before
	PutInt(Put(PutInt(Put(PutInt(Put(b, "@w "), HZ[k]), " "), s_on[k]), " "), s_off[k]);
	MON_Line(b);
}

static bool heard(int k) { return s_off[k] >= 0 && s_on[k] >= 20 && s_on[k] >= 5 * s_off[k]; }   // two converter steps, five times the quiet

static void again(void)
{
	s_at = 0;
	s_say = 0;
	s_start = gAppsUptimeMs + 700;                       // the key's beep over and the amplifier off
	s_draw = true;
}


static void enter(void) { again(); }
static void leave(void) { WIRE_Stop(); }

static AppsResult_t key(KEY_Code_t k)
{
	if (k == KEY_ACT_EXIT)
		return APPS_EXIT;
	if (KEY_Digit(k) == 0) {
		s_flat = !s_flat;
		again();
	} else if (k == KEY_ACT_MENU)
		again();
	return APPS_STAY;
}

static char *tenths(char *o, int v)
{
	if (v < 0)
		return Put(o, "-");
	return PutInt(Put(PutInt(o, v / 10), "."), v % 10);
}

static char *pad(char *b, char *o, int to)
{
	while (o < b + to)
		*o++ = ' ';
	*o = 0;
	return o;
}

static void draw(void)
{
	char b[32];
	int n = 0;

	for (int k = 0; k < s_at; k++)
		n += heard(k);
	Print(0, s_say ? s_say : s_at < TONES ? "MEASURING" : s_on[0] < 0 ? "NO SAMPLES" : n ? "TONE HEARD: WIRE" : "NO TONE: NO WIRE?",
	      s_say || s_at < TONES ? COLOR_DIM : n ? COLOR_RX : COLOR_TX);
	Print(1, "HZ     TONE   QUIET", COLOR_DIM);
	for (int k = 0; k < TONES; k++) {
		char *o = pad(b, PutInt(b, HZ[k]), 7);
		if (k < s_at)
			tenths(pad(b, tenths(o, s_on[k]), 14), s_off[k]);
		Print(2 + k, b, k < s_at && heard(k) ? COLOR_RX : COLOR_TEXT);
	}
	Put(PutInt(Put(b, s_flat ? "0 FILTER OFF  R " : "0 FILTER ON   R "), s_rest), "");
	Print(9, b, COLOR_DIM);
}

static AppsResult_t tick(bool full)
{
	const char *say = 0;

	if (full)
		Clear("WIRE TEST", "");
	if (s_at < TONES && gAppsUptimeMs >= s_start) {
		if (!(rd(0x30) & 1u))
			say = "RADIO CHIP IS OFF";               // broadcast FM in the VFO
		else if (RADIO_State() != RADIO_RX)
			say = "CLOSE THE SQUELCH";               // the speaker is on: the tone would be heard
		else {
			one(s_at++);
			s_start = gAppsUptimeMs + 50;
			s_draw = true;
		}
		if (say != s_say) {
			s_say = say;
			s_draw = true;
		}
	}
	if (full || s_draw) {
		s_draw = false;
		draw();
	}
	return APPS_STAY;
}

USER_APP_RX("WIRE TEST", enter, key, tick, leave, "PLAYS TONES ONLY THE\nWIRE HEARS. NOTHING\nIS TRANSMITTED.\nMENU  AGAIN\n0  FILTERS ON/OFF\nEXIT  LEAVE");
