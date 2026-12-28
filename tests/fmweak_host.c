/* PC test of src/radio/fmweak.c: a station at full deviation counts as good and its sound is untouched, noise counts as noise,
 * clicks are limited, a weak station comes out in mono, duller and lower, and nothing runs over. tests/fmweak_host.py */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "radio/fmweak.h"

static int fails;
static void check(int ok, const char *what) { if (!ok) { fails++; printf("FAIL: %s\n", what); } }
static uint32_t seed = 1;
static int32_t rnd(int32_t a) { seed = seed * 1664525u + 1013904223u; return (int32_t)((int64_t)(int32_t)seed * a >> 31); }

/* 0.6 s of the raw signal: a stereo station (75 kHz = 12,868) and noise up to +-a on it */
static uint32_t run(int32_t a, int station)
{
	static uint32_t n;
	int32_t x[FMWEAK_RAW];

	for (int b = 0; b < 700; b++) {
		for (unsigned i = 0; i < FMWEAK_RAW; i++, n++) {
			double t = n / 600000.0, w = 2 * 3.14159265358979 * t;
			x[i] = station ? (int32_t)(12868 * (.45 * sin(w * 9000) + .1 * sin(w * 19000) + .4 * sin(w * 38000) * sin(w * 3000)
			                                    + .05 * sin(w * 57000))) : 0;
			x[i] += a ? rnd(a) : 0;
		}
		FMWEAK_In(x);
	}
	return FMWEAK_Level();
}

int main(void)
{
	int32_t x[FMWEAK_RAW];
	int16_t s[2 * FMWEAK_FRAMES], was[2 * FMWEAK_FRAMES];
	uint32_t weak;
	double in = 0, low = 0, high = 0;

	FMWEAK_Reset();
	check(FMWEAK_Level() == 0, "a new station starts as a good one");
	check(run(0, 1) == 0, "a clean station, all of its signals: good");
	check(run(1500, 1) == 0, "a little noise: still good");
	for (unsigned i = 0; i < 2 * FMWEAK_FRAMES; i++)
		s[i] = was[i] = (int16_t)rnd(32767);
	FMWEAK_Out(s);
	for (unsigned i = 0; i < 2 * FMWEAK_FRAMES; i++)
		check(s[i] == was[i], "a good station's sound is untouched");
	weak = run(5500, 1);
	check(weak > 0 && weak < 256, "more noise: weak");
	check(run(30000, 0) == 256, "noise only");

	for (unsigned i = 0; i < FMWEAK_RAW; i++)
		x[i] = i & 1u ? 51472 : -51472;
	FMWEAK_In(x);
	for (unsigned i = 0; i < FMWEAK_RAW; i++)
		check(x[i] == (i & 1u ? 16000 : -16000), "clicks are limited");

	/* at 256: left alone comes out on both sides, 300 Hz lower by 8 to 9 dB, 9 kHz by a lot more; full scale does not wrap */
	for (int f = 0; f < 2; f++)
		for (int b = 0; b < 100; b++) {
			for (unsigned i = 0; i < FMWEAK_FRAMES; i++) {
				double v = 32767 * sin(2 * 3.14159265358979 * (f ? 9000 : 300) * (b * 32 + (int)i) / 37500.0);
				s[2 * i] = (int16_t)v;
				s[2 * i + 1] = 0;
				if (!f && b >= 20) in += v * v / 4;
			}
			FMWEAK_Out(s);
			for (unsigned i = 0; b >= 20 && i < FMWEAK_FRAMES; i++) {
				check(s[2 * i] == s[2 * i + 1], "weak: mono");
				*(f ? &high : &low) += (double)s[2 * i] * s[2 * i];
			}
		}
	low = 10 * log10(low / in);
	high = 10 * log10(high / in);
	check(low < -8 && low > -9.5, "weak: lower");
	check(high < low - 12, "weak: less treble");
	for (int b = 0; b < 50; b++) {
		for (unsigned i = 0; i < 2 * FMWEAK_FRAMES; i++)
			s[i] = b & 1 ? -32768 : 32767;
		FMWEAK_Out(s);
		for (unsigned i = 0; i < 2 * FMWEAK_FRAMES; i++)
			check(abs(s[i]) <= 32767 * 97 / 256, "full scale does not wrap");
	}
	FMWEAK_Reset();
	check(FMWEAK_Level() == 0, "reset");
	printf("fmweak_host: %s (weak %u; at the weakest 300 Hz %.1f dB, 9 kHz %.1f dB)\n", fails ? "FAILED" : "all passed", (unsigned)weak, low, high);
	return fails != 0;
}
