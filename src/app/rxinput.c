/* Open-UV5R-Mini: which input a receiver app listens on. See app/rxinput.h. */
#include "bt/bt.h"
#include "app/rxinput.h"
#include "app/audiolink.h"
#include "driver/bk4819.h"
#include "driver/io.h"
#include "driver/system.h"
#include "driver/wire.h"
#include "lang/lang.h"
#include "radio/radio.h"
#include "ui/helper.h"
#include "ui/theme.h"
#if APP_FM_ENABLE
#include "platform/jl_sdk/fmrx.h"
#endif

#define SETTLE 2400u                     /* samples: 100 ms for the chip and the capacitors */
#define MEAN   1200u                     /* the last of them give the rest level */
#define N      4800u                     /* 200 ms */

typedef struct {
	int32_t i, q, sum, mean;
	uint32_t phase;
	volatile uint32_t n;
} Tone_t;
static Tone_t *s_t;                      /* on RXIN_Look's stack while it runs */

static int32_t sine(uint32_t phase)
{
	static const int16_t Q[17] = { 0, 3212, 6393, 9512, 12539, 15446, 18204, 20787, 23170, 25329, 27245, 28898, 30273,
	                               31356, 32137, 32609, 32767 };
	unsigned a = phase >> 26, k = a & 31u;
	int32_t v = Q[k > 16u ? 32u - k : k];

	return a & 32u ? -v : v;
}

static void tap(const int16_t *x, uint32_t n)   /* in the sampler's interrupt */
{
	Tone_t *t = s_t;

	for (; n && t->n < SETTLE + N; n--, x++, t->n++) {
		if (t->n >= SETTLE) {
			int32_t v = *x - t->mean;
			t->i += v * sine(t->phase) >> 11;
			t->q += v * sine(t->phase + 0x40000000u) >> 11;
			t->phase += (uint32_t)((1000ull << 32) / WIRE_RATE);
		} else if (t->n >= SETTLE - MEAN)
			t->sum += *x;
		if (t->n == SETTLE - 1u)
			t->mean = t->sum / (int32_t)MEAN;
	}
}

/* The power of the 1000 Hz on PC6 (a converter step is 32, squared); -1: the sampler did not run. */
static int32_t hear(void)
{
	Tone_t t = { 0 };

	s_t = &t;
	if (!WIRE_Start(tap))
		return -1;
	for (int ms = 0; ms < 500 && t.n < SETTLE + N; ms++)
		SYSTEM_DelayMs(1);
	WIRE_Stop();
	if (t.n < SETTLE + N)
		return -1;
	t.i /= 4 * (int32_t)N;
	t.q /= 4 * (int32_t)N;
	return t.i * t.i + t.q * t.q;
}

bool RXIN_Look(void)
{
	static const uint8_t KEEP[4] = { 0x2B, 0x47, 0x48, 0x71 };
	uint16_t keep[4];
	int32_t off, on;

	if ((RADIO_State() != RADIO_RX && RADIO_State() != RADIO_RX_OPEN) || RADIO_Probing() || WIRE_On() ||
	    !(BK4819_ReadRegister(0x30) & 1u))
		return false;
	IO_Amp(AUDIO_RX, false);             /* nobody hears the tone; RADIO_Apply gives the squelch its speaker back */
	for (unsigned k = 0; k < 4u; k++)
		keep[k] = BK4819_ReadRegister(KEEP[k]);
	BK4819_WriteRegister(0x2B, (uint16_t)(keep[0] | 0x0707u));               /* no filters */
	BK4819_WriteRegister(0x47, (uint16_t)((keep[1] & ~0x0F00u) | 0x0300u));   /* the output: the tone */
	BK4819_WriteRegister(0x48, 0xB3BF);
	BK4819_WriteRegister(0x70, 0);
	BK4819_WriteRegister(0x71, 10324);                                       /* 1000 Hz */
	BK4819_WriteRegister(0x30, 0);
	BK4819_WriteRegister(0x30, 0x0302);
	off = hear();
	BK4819_WriteRegister(0x70, 0x8000u | 32u << 8);
	on = off < 0 ? -1 : hear();
	BK4819_WriteRegister(0x70, 0);
	BK4819_WriteRegister(0x30, 0);
	for (unsigned k = 0; k < 4u; k++)
		BK4819_WriteRegister(KEEP[k], keep[k]);
	RADIO_Apply();                                                           /* receive as before */
	if (on < 0)
		return false;
	gWireFound = on >= 64 * 64 && on / 25 >= off ? WIRE_THERE : WIRE_NONE;   /* two steps of 128, and five times the quiet */
	return true;
}

void RXIN_Need(void)
{
	if (gRxAudio == RX_AUDIO_AUTO && gWireFound == WIRE_NOT_LOOKED)
		(void)RXIN_Look();
}

static void row(int r, const char *text, uint16_t color)
{
	UI_PrintPadded(text, 2, (uint8_t)(16 + 11 * r), color, COLOR_BG, 21);
}

bool RXIN_Open(const char *name, bool voice)
{
	char b[22];
	unsigned n = 0;
	bool in;

#if APP_FM_ENABLE
	SYSTEM_DelayMs(100);                 /* the key's beep */
	FMRX_BeepCancel();
#endif
	for (const char *s = TR_STARTING; *s && n < sizeof b - 1u; )
		b[n++] = *s++;
	if (n < sizeof b - 1u)
		b[n++] = ' ';
	for (; *name && n < sizeof b - 1u; )
		b[n++] = *name++;
	b[n] = 0;
	for (int r = -1; r < 10; r++)
		row(r, "", COLOR_TEXT);
	row(2, b, COLOR_TEXT);
	row(4, TR_WIRE_CHECKING, COLOR_DIM);
	(void)RXIN_Look();
	in = RX_AUDIO_FEATURE.internal();
	row(4, gWireFound == WIRE_THERE ? TR_WIRE_DETECTED : gWireFound == WIRE_NONE ? TR_WIRE_NOT_DETECTED : TR_WIRE_NOT_CHECKED,
	    gWireFound == WIRE_THERE ? COLOR_RX : COLOR_WARN);
	row(5, in ? TR_RX_USING_INTERNAL : TR_RX_USING_WIRE, COLOR_TEXT);
	if (voice && !(in && (AUDIO_On() || (gBtRaw.links && gBtRaw.spare[1])))) {  /* the voice goes to a phone (Listen) or to a Bluetooth speaker */
		row(7, in ? TR_RX_INFO_ONLY : gWireFound == WIRE_NONE ? TR_RX_WIRE_FORCED : "", COLOR_WARN);
		row(8, in ? TR_RX_NO_VOICE : "", COLOR_WARN);
	}
	SYSTEM_DelayMs(voice && in ? 2000 : 1200);
	return in;
}
