/* The FM radio's sound to the phone (src/app/audiolink.c, AUDIO_Fm): the rate, the pitch, and what folds back. tests/rxinput_host.py */
#include <math.h>
#include <stdio.h>
#include "app/audiolink.h"
#include "driver/wire.h"
#include "radio/radio.h"

static bool taken;
bool WIRE_StartRx(WireTap_t f) { (void)f; return taken = true; }
void WIRE_Stop(void) { taken = false; }
bool WIRE_On(void) { return taken; }
void RXIN_Need(void) {}
static RadioState_t state = RADIO_RX;
RadioState_t RADIO_State(void) { return state; }
static int bad;
static void ok(bool c, const char *w) { printf("%s %s\n", c ? "ok  " : "FAIL", w); bad += !c; }
static const short STEPS[89] = { 7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118,
	130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707,
	1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289,
	16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767 };
static double play(double hz, double *at, unsigned *lines)   /* a second of a tone: the level at the pitch *at of what the phone gets */
{
	char l[AUDIO_LINE + 1];
	double re = 0, im = 0;
	unsigned n = 0, t = 0;

	*lines = 0;
	AUDIO_Start();
	for (unsigned b = 0; b < 37500u / 32u; b++) {
		int16_t x[64];
		for (unsigned i = 0; i < 32u; i++, t++)
			x[2 * i] = x[2 * i + 1] = (int16_t)(12000 * sin(2 * M_PI * hz * t / 37500.0));
		AUDIO_Fm(x);
		while (AUDIO_Line(l)) {
			unsigned v = 0;
			static const int MV[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };
			++*lines;
			for (unsigned j = 0; j < 4u; j++)
				v |= (unsigned)(l[2 + j] - '0') << (6 * j);
			int p = (short)(v & 0xFFFFu), ix = (int)(v >> 16 & 127u);
			for (unsigned g = 0, k = 6; k < AUDIO_LINE; k += 4) {
				for (v = g = 0; g < 4u; g++)
					v |= (unsigned)(l[k + g] - '0') << (6 * g);
				for (g = 0; g < 6u; g++, n++, v >>= 4) {
					int s = STEPS[ix], d = s >> 3;
					if (v & 4) d += s;
					if (v & 2) d += s >> 1;
					if (v & 1) d += s >> 2;
					p += v & 8 ? -d : d;
					p = p > 32767 ? 32767 : p < -32768 ? -32768 : p;
					ix += MV[v & 7]; ix = ix < 0 ? 0 : ix > 88 ? 88 : ix;
					if (n >= 1200u) { re += p * cos(2 * M_PI * *at * n / 6000.0); im += p * sin(2 * M_PI * *at * n / 6000.0); }
				}
			}
		}
	}
	AUDIO_Stop();
	return 2 * sqrt(re * re + im * im) / (n - 1200u);
}
int main(void)
{
	unsigned lines;
	double f = 1000, a = play(1000, &f, &lines);
	printf("     1000 Hz comes out at %.0f of 12000, %u lines a second\n", a, lines);
	ok(lines >= 48u && lines <= 50u, "50 lines a second: the phone's clock is kept");
	ok(a > 7000, "1000 Hz is 1000 Hz, and loud");
	f = 1000; a = play(7000, &f, &lines);     /* 7000 - 6000 */
	printf("     7000 Hz folds back to 1000 Hz at %.0f\n", a);
	ok(a < 1200, "what the phone's rate cannot carry is 20 dB down");
	state = RADIO_RX_OPEN;
	{
		char l[AUDIO_LINE + 1]; int16_t x[64] = { 0 }; unsigned n = 0;
		AUDIO_Start(); AUDIO_Tick(true);
		for (unsigned i = 0; i < 300u; i++) { AUDIO_Fm(x); while (AUDIO_Line(l)) n++; }
		ok(taken && !n, "not while the receiver's input runs: one source at a time");
		AUDIO_Stop();
		for (unsigned i = 0; i < 300u; i++) AUDIO_Fm(x);
		ok(!AUDIO_Line(l), "nothing with Listen off");
	}
	return bad != 0;
}
