/* Is it being charged? src/app/battery.c on what Sean's radio measured (2026-11-30, a value a second, mV, the charger in at 48 s and out
 * at 95 s, the screen dimmed at 20 s, lit and on another screen from 230 s), and on made-up days.
 *   gcc -std=c11 -Isrc -o build/charge_host tests/charge_host.c && build/charge_host */
#include <stdio.h>
#include <stdlib.h>
#include "../src/app/battery.c"

uint8_t CALIB_Byte(uint16_t a) { (void)a; return 0xFF; }
bool CALIB_Present(void) { return false; }

static const struct { short s, mv; } REC[] = {
#include "charge_rec.h"
};
static int bad, t;
static void check(int ok, const char *what) { bad += !ok; printf("%s %s\n", ok ? "ok   " : "FAIL ", what); }
static void feed(double mv, unsigned load) { t++; BATTERY_Watch((uint32_t)(mv * 1280 / 435 + .5), load); }
static void fresh(void) { s_charging = false; s_load = s_peak_load = 0; s_still = s_rest = 0; s_mvs = s_longs = 0; t = 0; s_started = true; }
static double noise(double a) { return a * (rand() % 2001 - 1000) / 1000.0; }

int main(void)
{
	int on = 0, off = 0;

	fresh();
	for (unsigned i = 0; i < sizeof REC / sizeof REC[0]; i++) {
		int s = REC[i].s;
		feed(REC[i].mv, s < 20 ? 1 : s < 230 ? 2 : 3);
		if (BATTERY_Charging() && !on)
			on = s;
		if (!BATTERY_Charging() && on && !off)
			off = s;
		if (s == 47)
			check(!BATTERY_Charging(), "not before it is plugged in");
		if (s == 90)
			check(BATTERY_Charging(), "charging while it is");
	}
	printf("      on at %d s, off at %d s\n", on, off);
	check(on >= 48 && on <= 56, "seen within seconds");
	check(off >= 95 && off <= 103, "and its end");
	check(!BATTERY_Charging(), "not to the end");

	/* a day of use, no charger: falling, with noise, loads that come and go, transmissions and their recovery */
	fresh();
	srand(5);
	double v = 8100, sag = 0;
	int wrong = 0;
	for (int i = 0; i < 80000; i++) {
		unsigned load = 1 + (i / 700) % 4;
		v -= .016;
		sag *= .985;
		if (i % 1900 < 25) {
			BATTERY_Sagged();
			sag = 120;
			t++;
			continue;
		}
		feed(v - sag - 17.0 * (load - 1) + noise(5), i % 1900 < 40 ? 0 : load);
		wrong += BATTERY_Charging();
	}
	check(!wrong, "a day without a charger: never");

	/* plugged in unseen, while a station is heard: it climbs */
	fresh();
	for (int i = 0; i < 100; i++)
		feed(7500 + noise(4), 1);
	for (int i = 0; i < 60; i++)
		feed(7500 + noise(60), 0);
	for (int i = 0; i < 600; i++)
		feed(7570 + i * .12 + noise(4), 1);
	check(BATTERY_Charging(), "plugged in unseen: by its climbing");
	/* and pulled unseen: it sinks back */
	for (int i = 0; i < 20; i++)
		feed(7600, 0);
	for (int i = 0; i < 700; i++)
		feed(7570 - (i < 300 ? i * .08 : 24) + noise(4), 1);
	check(!BATTERY_Charging(), "pulled unseen: by its sinking");
	/* full, the current small */
	fresh();
	for (int i = 0; i < 30; i++)
		feed(8300, 1);
	for (int i = 0; i < 3000; i++)
		feed(8380 + noise(5), 1);
	check(BATTERY_Charging(), "full and still plugged in: stays");
	for (int i = 0; i < 20; i++)
		feed(8335 + noise(4), 1);
	check(!BATTERY_Charging(), "then pulled");
	/* pulled while an app is open, its sinking missed too: lower than it was at the same load */
	fresh();
	for (int i = 0; i < 30; i++)
		feed(7600, 1);
	for (int i = 0; i < 300; i++)
		feed(7670 + i * .05 + noise(4), 1);
	for (int i = 0; i < 400; i++)
		feed(7590, 0);
	for (int i = 0; i < 60; i++)
		feed(7600 + noise(4), 2);        /* lit */
	check(BATTERY_Charging(), "pulled in an app: not seen yet");
	for (int i = 0; i < 40; i++)
		feed(7605 + noise(4), 1);
	check(!BATTERY_Charging(), "but with the next quiet half minute");
	/* asleep: every 100 ms */
	fresh();
	s_charging = false;
	BATTERY_Slept();
	int woke = 0, n = 0;
	for (int i = 0; i < 36000; i++)          /* an hour, nothing happens; a small drift, noise, the screen's going off before */
		woke += BATTERY_WatchSleep((uint32_t)((7600 - i * .002 + (i < 15 ? -40 : 0) + noise(6)) * 640 / 435));
	check(!woke, "asleep for an hour: not woken");
	for (n = 0; n < 20 && !BATTERY_WatchSleep((uint32_t)((7528 + 60 + noise(6)) * 640 / 435)); n++)
		;
	check(n <= 2 && BATTERY_Charging(), "asleep, the charger comes: woken at once");
	printf("      after %d readings of 100 ms\n", n + 1);
	for (int ramp = 1; ramp < 7; ramp++) {           /* plugged in slowly, or readings taken meanwhile */
		fresh();
		BATTERY_Slept();
		for (int i = 0; i < 200; i++)
			(void)BATTERY_WatchSleep((uint32_t)(7600 * 640 / 435));
		woke = 0;
		for (int i = 1; i < ramp + 8; i++)
			woke += BATTERY_WatchSleep((uint32_t)((7600 + (i < ramp ? 55 * i / ramp : 55) + noise(5)) * 640 / 435));
		check(woke == 1, "asleep, plugged in over some readings: woken once");
	}
	fresh();
	s_charging = true;
	BATTERY_Slept();
	woke = 0;
	for (int i = 0; i < 6000; i++)
		woke += BATTERY_WatchSleep((uint32_t)((7588 + i * .01 + noise(6)) * 640 / 435));
	check(!woke && BATTERY_Charging(), "charging on: not woken again");
	for (int i = 0; i < 30; i++)
		woke += BATTERY_WatchSleep((uint32_t)((7588 + noise(6)) * 640 / 435));
	check(!woke && !BATTERY_Charging(), "pulled asleep: seen, not woken");
	/* a restart while charging: from what was kept */
	static const struct { int mv; unsigned magic; bool want; const char *w; } K[] = {
		{ 7660, KEPT, true, "restarted while charging: known" }, { 7645, KEPT, true, "the same, lit meanwhile" },
		{ 7605, KEPT, false, "pulled during the restart: not charging" }, { 7660, 0, false, "nothing kept: not charging" } };
	for (int k = 0; k < 4; k++) {
		fresh();
		s_charging = true;
		keep(7665);
		s_kept.magic = K[k].magic;
		fresh();
		s_started = false;
		for (int i = 0; i < 9; i++)
			feed(K[k].mv, 1);
		check(BATTERY_Charging() == K[k].want, K[k].w);
	}
	/* the ADC doesn't answer */
	BATTERY_Watch(0xFFFFFFFFu, 1);
	check(!BATTERY_Charging(), "no reading: nothing");
	printf(bad ? "%d FAILED\n" : "charge_host: all passed\n", bad);
	return bad != 0;
}
