/* PC test of the real src/driver/wire.c pause/fill path (tests/analog_host.py builds and runs it).
 *
 * The path ADC_Sum uses (WIRE_Pause/WIRE_Resume) puts the samples it missed into the ring as the last value, so the
 * block timing stays; WIRE_Count grows by the filled ones and WIRE_Filled says how many of those there were. This test
 * runs those production functions and the production interrupt with the chip's registers replaced by words
 * (WIRE_HOST_TEST), so a regression in that accounting is visible in make check; the ADC's own polled conversion is a
 * separate hardware path and is not linked here.
 */
#include <stdio.h>
#include <stdint.h>
#include "driver/wire.h"

static uint32_t raw_now;
static volatile uint32_t taps, tap_n;
static int16_t seen[4096];
static uint32_t seen_n;

static void tap(const int16_t *x, uint32_t n)
{
	taps++;
	tap_n = n;
	for (uint32_t i = 0; i < n && seen_n < sizeof seen / sizeof seen[0]; i++)
		seen[seen_n++] = x[i];
}

/* the chip's pieces the wire driver uses, in the host build */
uint32_t SYSTEM_Raw(void) { return raw_now; }
static uint32_t tps = 1000u;
uint32_t SYSTEM_TicksPerSec(void) { return tps; }
bool IRQ_GlobalIsOn(void) { return true; }
void IRQ_InitKeep(void) {}
void IRQ_GlobalOn(void) {}
void IRQ_Request(uint8_t n, uint8_t priority, void (*h)(void)) { (void)n; (void)priority; (void)h; }
void IRQ_Free(uint8_t n) { (void)n; }

#include "../src/driver/wire.c"

static int fails;
static void ok(bool cond, const char *what)
{
	printf("%s %s\n", cond ? "ok  " : "FAIL", what);
	if (!cond)
		fails++;
}

static void sample(uint16_t adc)
{
	ADC_RES = adc;
	t1_irq();
}

int main(void)
{
	ok(WIRE_Start(tap), "WIRE_Start takes the wire");
	ok(!WIRE_Start(tap), "a second WIRE_Start is refused");
	raw_now = 0;

	/* two samples, then ADC_Sum's pause: 10 ms at 1 kHz raw is 240 missed samples */
	sample(512 + 1);
	sample(512 + 2);
	ok(WIRE_Count() == 2 && WIRE_Filled() == 0, "two real samples counted, none filled");
	ok(WIRE_Pause(), "WIRE_Pause pauses a running wire");
	ok(!WIRE_Pause(), "a second WIRE_Pause changes nothing");
	raw_now = 10;
	WIRE_Resume(true);
	ok(WIRE_Count() == 242, "10 ms of pause adds exactly 240 samples");
	ok(WIRE_Filled() == 240, "all 240 missed samples are filled");
	ok(taps == 7 && tap_n == WIRE_BLOCK, "the filled samples reach the tap in whole blocks");
	ok(seen_n == 224 && seen[0] == 16 && seen[1] == 32, "the two real samples reach the tap in its blocks");
	{
		bool all_last = true;

		for (uint32_t i = 2; i < seen_n; i++)
			all_last = all_last && seen[i] == 32;
		ok(all_last, "every filled sample that reached the tap is the last real one");
	}

	/* resume(false) is not a pause, and a resume after the pause does not fill twice */
	WIRE_Resume(false);
	ok(WIRE_Count() == 242 && WIRE_Filled() == 240, "WIRE_Resume(false) changes nothing");

	/* one sample after resume is real again */
	sample(512 + 3);
	ok(WIRE_Count() == 243 && WIRE_Filled() == 240, "the first sample after resume is a real one");

	/* a long pause is capped at WIRE_RATE / 10, so a late resume cannot flood the ring */
	ok(WIRE_Pause(), "pause again");
	raw_now = 1000;
	WIRE_Resume(true);
	ok(WIRE_Filled() == 240 + WIRE_RATE / 10u, "a long pause fills at most 100 ms");

	/* a whole block of fills: 32 ms at 1 kHz raw is 768 samples, exactly 24 blocks, all of them the last value */
	WIRE_Stop();
	seen_n = 0;
	raw_now = 0;
	ok(WIRE_Start(tap), "the wire starts again for the whole-block case");
	WIRE_Pause();
	raw_now = 32;
	WIRE_Resume(true);
	{
		bool all_zero = seen_n == 768;

		for (uint32_t i = 0; i < seen_n; i++)
			all_zero = all_zero && seen[i] == 0;
		ok(all_zero, "a complete block of 768 filled samples is all the last value");
	}

	/* the interrupt held off, as Bluetooth does: 1 s at the timer's own 375 kHz, 10 to 13 samples lost every 100 ms */
	WIRE_Stop();
	tps = 375000u;
	raw_now = 60000u;                    /* the 16-bit timer wraps on the way */
	seen_n = 0;
	ok(WIRE_Start(tap), "the wire starts at the real clock");
	{
		uint32_t lost = 0, k, worst = 0;

		for (k = 1; k <= WIRE_RATE; k++) {
			raw_now = 60000u + (uint32_t)((uint64_t)k * 375000u / WIRE_RATE) + k % 7u;   /* and never quite on time */
			if (k % 2400u >= 1000u && k % 2400u < 1010u + k / 2400u % 4u) {
				lost++;
				continue;
			}
			sample(512 + 5);
			uint32_t off = k > WIRE_Count() ? k - WIRE_Count() : WIRE_Count() - k;
			if (off > worst)
				worst = off;
		}
		ok(lost > 100u && worst <= 1u, "samples lost to a late interrupt are made up at once");
		ok(WIRE_Filled() >= lost - 1u && WIRE_Filled() <= lost + 1u, "and only those: an interrupt a little late adds none");
	}

	/* and ADC_Sum's pauses at that clock, over and over: no part of a sample is lost each time */
	{
		uint32_t n0 = WIRE_Count(), t0 = raw_now, k;

		for (k = 0; k < 200u; k++) {
			raw_now += 7u;
			WIRE_Pause();
			raw_now += 3737u;
			WIRE_Resume(true);
			raw_now += 9u;
			sample(512 + 5);
		}
		uint32_t due = (uint32_t)((uint64_t)(raw_now - t0) * WIRE_RATE / 375000u), got = WIRE_Count() - n0;
		ok(got + 2u >= due && got <= due + 2u, "200 pauses of 10 ms leave the timing where it was");
	}

	/* a pause with no wire, and a stop, change nothing */
	WIRE_Stop();
	ok(!WIRE_On(), "WIRE_Stop stops the wire");
	ok(!WIRE_Pause(), "WIRE_Pause with no wire is refused");
	WIRE_Stop();

	ok(WIRE_Start(tap), "the wire can start again after a stop");
	WIRE_Stop();
	ok(!WIRE_On(), "and stops again");

	printf(fails ? "FAIL: %d\n" : "all ok\n", fails);
	return fails != 0;
}
