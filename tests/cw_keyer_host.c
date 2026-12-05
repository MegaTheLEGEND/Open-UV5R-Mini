/* Open-UV5R-Mini: measure the keyer's actual edge sequence on a virtual clock. These tests exercise operator actions
 * (holds, taps, squeezes and release), not a second copy of its state machine.
 *
 * The keyer is the MORSE app's (UV-5R-Mini-Apps/morseapp/keyer.c): the owner's 1.0.15-p3 CW build's tests/keyer_host.c
 * verbatim, against the app's copy. tests/cw_keyer_host.py builds it; it skips without the apps checkout. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "keyer.h"

static unsigned fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { printf("FAIL: " __VA_ARGS__); putchar('\n'); fails++; } } while (0)

typedef struct { unsigned at; bool on; } Edge_t;
typedef struct { Keyer_t k; unsigned now, n, overruns; Edge_t e[64]; } Sim_t;

static void init(Sim_t *s, unsigned wpm, KeyerMode_t mode)
{
	*s = (Sim_t){0};
	KEYER_Init(&s->k, (uint8_t)wpm, mode);
}

static void step(Sim_t *s, unsigned mask, unsigned ms)
{
	KeyerEvent_t e;
	s->now += ms;
	KEYER_Input(&s->k, (uint8_t)mask);
	e = KEYER_Tick(&s->k, (uint16_t)ms);
	if (e & KEYER_OVERRUN)
		s->overruns++;
	if (e & (KEYER_ON | KEYER_OFF)) {
		CHECK((e & (KEYER_ON | KEYER_OFF)) != (KEYER_ON | KEYER_OFF), "two edges returned together");
		CHECK(s->n < sizeof s->e / sizeof s->e[0], "edge log overflow");
		if (s->n < sizeof s->e / sizeof s->e[0])
			s->e[s->n++] = (Edge_t){s->now, (e & KEYER_ON) != 0};
		CHECK(KEYER_Tone(&s->k) == ((e & KEYER_ON) != 0), "tone accessor disagrees with edge");
	}
}

static void run(Sim_t *s, unsigned mask, unsigned ms, unsigned quantum)
{
	while (ms) {
		unsigned d = ms < quantum ? ms : quantum;
		step(s, mask, d);
		ms -= d;
	}
}

static void edge(const Sim_t *s, unsigned i, unsigned at, bool on)
{
	CHECK(i < s->n && s->e[i].at == at && s->e[i].on == on,
	      "edge %u: want %s at %u ms, got %s at %u (total %u)", i, on ? "ON" : "OFF", at,
	      i < s->n && s->e[i].on ? "ON" : "OFF", i < s->n ? s->e[i].at : 0, s->n);
}

static void isolated_elements(void)
{
	for (unsigned w = 5; w <= 40; w++) {
		unsigned dot = 1200u / w;
		for (unsigned mask = KEYER_DIT; mask <= KEYER_DAH; mask++) {
			Sim_t s;
			unsigned mark = dot * (mask == KEYER_DAH ? 3u : 1u);
			init(&s, w, KEYER_MODE_A);
			step(&s, 0, 60000);             /* old idle time does not eat the first element */
			step(&s, mask, 0);
			CHECK(KEYER_RemainingMs(&s.k) == mark, "initial duration %u WPM", w);
			step(&s, 0, 1);
			run(&s, 0, mark + dot - 1, 1);
			CHECK(s.n == 2 && !KEYER_Busy(&s.k) && !s.overruns, "single element at %u WPM", w);
			edge(&s, 0, 60000, true);
			edge(&s, 1, 60000 + mark, false);
		}
	}
	puts("ok   isolated dits/dahs at every speed, 5-40 WPM");
}

static void repeats_and_squeeze(void)
{
	Sim_t s;
	init(&s, 20, KEYER_MODE_A);
	step(&s, KEYER_DIT, 0);
	run(&s, KEYER_DIT, 360, 2);
	step(&s, 0, 1);
	run(&s, 0, 119, 1);
	CHECK(s.n == 8 && !KEYER_Busy(&s.k), "held dit repeats four times");
	for (unsigned i = 0; i < 4; i++) {
		edge(&s, 2 * i, 120 * i, true);
		edge(&s, 2 * i + 1, 120 * i + 60, false);
	}
	init(&s, 20, KEYER_MODE_B);
	step(&s, KEYER_DAH, 0);
	run(&s, KEYER_DAH, 480, 3);
	step(&s, 0, 1);
	run(&s, 0, 239, 1);
	CHECK(s.n == 6 && !KEYER_Busy(&s.k), "held dah repeats three times");
	for (unsigned i = 0; i < 3; i++) {
		edge(&s, 2 * i, 240 * i, true);
		edge(&s, 2 * i + 1, 240 * i + 180, false);
	}
	init(&s, 20, KEYER_MODE_A);
	step(&s, KEYER_DIT | KEYER_DAH, 0);
	run(&s, KEYER_DIT | KEYER_DAH, 720, 1);
	step(&s, 0, 1);
	run(&s, 0, 119, 1);
	CHECK(s.n == 10 && !KEYER_Busy(&s.k), "continuous squeeze produces five alternating elements");
	static const unsigned at[] = {0, 60, 120, 300, 360, 420, 480, 660, 720, 780};
	for (unsigned i = 0; i < sizeof at / sizeof at[0]; i++)
		edge(&s, i, at[i], !(i & 1u));
	puts("ok   held paddles and sustained squeeze timing");
}

static void squeeze_release(void)
{
	for (unsigned mode = KEYER_MODE_A; mode <= KEYER_MODE_B; mode++) {
		for (unsigned in_gap = 0; in_gap <= 1; in_gap++) {
			Sim_t s;
			init(&s, 20, (KeyerMode_t)mode);
			step(&s, 3, 0);
			run(&s, 3, in_gap ? 79 : 29, 1);
			step(&s, 0, 1);
			run(&s, 0, 500, 1);
			CHECK(s.n == (mode == KEYER_MODE_A ? 2u : 4u), "mode %u release in %s", mode, in_gap ? "gap" : "mark");
			edge(&s, 0, 0, true);
			edge(&s, 1, 60, false);
			if (mode == KEYER_MODE_B) {
				edge(&s, 2, 120, true);
				edge(&s, 3, 300, false);
			}
			CHECK(!KEYER_Busy(&s.k) && !s.overruns, "squeeze release finishes cleanly");
		}
		/* The two switches need not open on the very same sample. */
		Sim_t s;
		init(&s, 20, (KeyerMode_t)mode);
		step(&s, KEYER_DAH, 0);
		run(&s, KEYER_DAH, 20, 1);
		step(&s, 3, 1);
		run(&s, 3, 20, 1);
		step(&s, KEYER_DIT, 1);
		step(&s, 0, 1);
		run(&s, 0, 500, 1);
		CHECK(s.n == (mode == KEYER_MODE_A ? 2u : 4u), "staggered squeeze release mode %u", mode);
		edge(&s, 1, 180, false);
		if (mode == KEYER_MODE_B) {
			edge(&s, 2, 240, true);
			edge(&s, 3, 300, false);
		}
	}
	puts("ok   A/B squeeze release during marks/gaps and staggered contacts");
}

static void tap_memory(void)
{
	for (unsigned mode = KEYER_MODE_A; mode <= KEYER_MODE_B; mode++) {
		Sim_t s;
		init(&s, 20, (KeyerMode_t)mode);
		step(&s, KEYER_DIT, 0);
		step(&s, 0, 10);
		step(&s, KEYER_DAH, 10);
		step(&s, 0, 5);                    /* opposite tap ends before the first element does */
		run(&s, 0, 500, 1);
		CHECK(s.n == 4 && !s.overruns, "opposite paddle tap retained, mode %u", mode);
		edge(&s, 2, 120, true);
		edge(&s, 3, 300, false);
		init(&s, 20, (KeyerMode_t)mode);
		step(&s, KEYER_DAH, 0);
		step(&s, 0, 1);
		step(&s, KEYER_DIT, 19);
		step(&s, 0, 10);
		step(&s, KEYER_DAH, 10);
		step(&s, 0, 5);
		run(&s, 0, 600, 1);
		CHECK(s.n == 6 && !s.overruns, "two separate taps queued, mode %u", mode);
		edge(&s, 2, 240, true);
		edge(&s, 3, 300, false);
		edge(&s, 4, 360, true);
		edge(&s, 5, 540, false);
	}
	/* Contacts sampled before Tick(0) preserve the first paddle's identity. */
	Sim_t s;
	init(&s, 20, KEYER_MODE_A);
	KEYER_Input(&s.k, KEYER_DAH);
	step(&s, 3, 0);
	CHECK(KEYER_RemainingMs(&s.k) == 180, "first contact wins when squeeze follows before service");
	puts("ok   element memory for short and alternating taps");
}

static void configuration_and_faults(void)
{
	Sim_t s;
	init(&s, 0, (KeyerMode_t)99);
	CHECK(s.k.wpm == 15 && s.k.mode == KEYER_MODE_A, "invalid initial settings use defaults");
	CHECK(!KEYER_SetConfig(&s.k, 4, KEYER_MODE_A), "reject low speed");
	CHECK(!KEYER_SetConfig(&s.k, 41, KEYER_MODE_A), "reject high speed");
	CHECK(!KEYER_SetConfig(&s.k, 20, (KeyerMode_t)2), "reject unknown mode");
	CHECK(KEYER_SetConfig(&s.k, 20, KEYER_MODE_B), "idle reconfiguration");
	step(&s, 0x80, 0);
	CHECK(!KEYER_Busy(&s.k), "irrelevant contact bits ignored");
	step(&s, KEYER_DIT, 0);
	CHECK(!KEYER_SetConfig(&s.k, 40, KEYER_MODE_A), "cannot change timing mid-mark");
	step(&s, 0, 60);
	CHECK(!KEYER_SetConfig(&s.k, 40, KEYER_MODE_A), "cannot change timing mid-gap");
	step(&s, 0, 60);
	CHECK(KEYER_SetConfig(&s.k, 40, KEYER_MODE_A), "can change after completed gap");
	step(&s, KEYER_DAH, 0);
	KEYER_Reset(&s.k);
	CHECK(!KEYER_Busy(&s.k) && !KEYER_Tone(&s.k) && s.k.wpm == 40, "reset drops held and queued inputs");
	init(&s, 20, KEYER_MODE_A);
	step(&s, KEYER_DIT, 0);
	step(&s, KEYER_DIT, 67);              /* seven ms late: gap is still a full 60 ms */
	CHECK(KEYER_RemainingMs(&s.k) == 60 && !s.overruns, "small lateness never compresses next gap");
	step(&s, KEYER_DIT, 60);
	edge(&s, 2, 127, true);
	init(&s, 20, KEYER_MODE_A);
	step(&s, KEYER_DIT, 0);
	step(&s, KEYER_DIT, 120);             /* a full second edge would have been due */
	CHECK(s.overruns == 1 && KEYER_Faulted(&s.k) && !KEYER_Tone(&s.k) && !KEYER_Busy(&s.k), "late mark stops and latches fault");
	step(&s, KEYER_DIT, 60000);
	CHECK(s.n == 2 && !KEYER_SetConfig(&s.k, 15, KEYER_MODE_A), "held paddle cannot restart after overrun");
	KEYER_Reset(&s.k);
	CHECK(!KEYER_Faulted(&s.k) && !KEYER_Busy(&s.k), "explicit reset clears overrun");
	init(&s, 20, KEYER_MODE_A);
	step(&s, KEYER_DIT, 0);
	step(&s, KEYER_DIT, 60);
	step(&s, KEYER_DIT, 120);
	CHECK(s.overruns == 1 && s.n == 2 && !KEYER_Tone(&s.k), "late gap does not replay a missed tone");
	init(&s, 20, KEYER_MODE_A);
	step(&s, KEYER_DIT, 0);
	step(&s, 0, 60);
	step(&s, 0, 60000);
	CHECK(!s.overruns && !KEYER_Busy(&s.k), "late idle transition has no missed edge");
	puts("ok   configuration, reset, late service and fault latch");
}

static void polling_jitter(void)
{
	static const unsigned quantum[] = {1, 4, 2, 5, 3};
	for (unsigned w = 20; w <= 35; w += 15) {
		for (unsigned mask = KEYER_DIT; mask <= KEYER_DAH; mask++) {
			Sim_t s;
			unsigned i = 0, dot = 1200u / w, mark = dot * (mask == KEYER_DAH ? 3u : 1u);
			init(&s, w, KEYER_MODE_B);
			step(&s, mask, 0);
			while (s.n < 12 && s.now < 5000) {
				step(&s, mask, quantum[i % (sizeof quantum / sizeof quantum[0])]);
				i++;
			}
			step(&s, 0, 0);
			run(&s, 0, 500, 1);
			CHECK(s.n == 12 && !s.overruns && !KEYER_Busy(&s.k), "jitter run ends without extra elements");
			for (i = 0; i + 1 < s.n; i += 2) {
				unsigned width = s.e[i + 1].at - s.e[i].at;
				CHECK(width >= mark && width <= mark + 4, "jitter mark %u, expected %u..%u", width, mark, mark + 4);
				if (i) {
					unsigned gap = s.e[i].at - s.e[i - 1].at;
					CHECK(gap >= dot && gap <= dot + 4, "jitter gap %u, expected %u..%u", gap, dot, dot + 4);
				}
			}
		}
	}
	puts("ok   variable 1-5 ms service never shortens elements or gaps");
}

int main(void)
{
	isolated_elements();
	repeats_and_squeeze();
	squeeze_release();
	tap_memory();
	configuration_and_faults();
	polling_jitter();
	printf("%u checks, %u failures\n", checks, fails);
	return fails != 0;
}
