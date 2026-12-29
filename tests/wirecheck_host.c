/* wirecheck.h of the voice apps (UV-5R-Mini-Apps) with a made-up radio chip and wire: python tests/wirecheck_host.py */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app/userapp.h"
#include "wirecheck.h"

static uint16_t regs[128], was[128];
static WireTap_t s_tap;
static double t, level, hum, noise, rest = 470;           /* converter steps */
static RadioState_t state = RADIO_RX;
static bool lost;
static int looks;
uint32_t gAppsUptimeMs;

void BK4819_WriteRegister(uint8_t r, uint16_t v)
{
	assert(!(r == 0x30 && (v & 0x00FCu)));               /* no PLL, VCO, PA or microphone bit: nothing transmitted */
	assert(r != 0x33 && r != 0x36 && r != 0x38 && r != 0x39 && r != 0x50);
	regs[r] = v;
}
uint16_t BK4819_ReadRegister(uint8_t r) { return regs[r]; }
void RADIO_Apply(void) { assert(regs[0x30] == 0 && regs[0x70] == 0); regs[0x30] = 0xBFF1; looks++; }
RadioState_t RADIO_State(void) { return state; }
bool WIRE_On(void) { return s_tap != 0; }
bool WIRE_Start(WireTap_t f) { if (s_tap) return false; s_tap = f; return true; }
void WIRE_Stop(void) { s_tap = 0; }
void SYSTEM_DelayMs(uint32_t ms)
{
	int16_t x[24];

	for (gAppsUptimeMs += ms; ms; ms--) {
		for (int i = 0; i < 24; i++, t += 1 / 24000.0) {
			double v = rest + hum * sin(2 * M_PI * 60 * t) + noise * (rand() / (double)RAND_MAX * 2 - 1);
			if (regs[0x30] == 0x0302 && (regs[0x70] & 0x8000u) && (regs[0x47] & 0x0F00u) == 0x0300u)
				v += level * sin(2 * M_PI * regs[0x71] / 10.32444 * t);
			v = v < 0 ? 0 : v > 1023 ? 1023 : v;
			x[i] = (int16_t)(((int)floor(v + .5) - 512) * 16);
		}
		if (s_tap && !lost)
			s_tap(x, 24);
	}
}

static bool newer;                                        /* a system that looks for the wire itself */
static int opened;
static bool rx_open(const char *n, bool v) { opened += n && v; return true; }
const void *SYS_Feature(uint16_t id, uint16_t rev)
{
	static const RxAudioFeature_t rx = { sizeof rx, RX_AUDIO_FEATURE_REV, 0, 0, rx_open };
	return newer && id == SYS_FEATURE_RX_AUDIO && rev <= rx.rev ? &rx : 0;
}

static void run(int want, const char *what)              /* an opening of the app */
{
	uint32_t t0 = gAppsUptimeMs += 1000;
	int drawn = 0, n = looks;

	s_wc = WC_NOT_YET;
	s_wc_open = 0;
	while (gAppsUptimeMs - t0 < 5000u) {
		gAppsUptimeMs += 10;
		drawn += wc_tick(true);
		if (s_wc == WC_NOT_YET)
			assert(gAppsUptimeMs - t0 < 750u);
	}
	printf("%-44s %-9s state %d\n", what, wc_title(), s_wc);
	assert(s_wc == want && looks == n + 1 && drawn == (want == WC_NONE) && !s_tap);
	assert(!strcmp(wc_title(), want == WC_NONE ? "NO WIRE?" : "RX ONLY"));
	assert(!memcmp(regs, was, sizeof regs));             /* the chip as it was */
}

int main(void)
{
	regs[0x30] = 0xBFF1; regs[0x47] = 0x6042; regs[0x48] = 0xB2BF; regs[0x2B] = 0x0100; regs[0x71] = 0x1234;
	memcpy(was, regs, sizeof regs);
	noise = 1;
	level = 126; run(WC_WIRE, "a wire, the tone as on the radio with one");
	level = 12.6; run(WC_WIRE, "a tenth of that");
	level = 500; rest = 512; run(WC_WIRE, "the whole range"); rest = 470;
	level = 5; hum = 40; run(WC_WIRE, "a weak tone in the mains' hum");
	level = 0; run(WC_NONE, "no wire, hum on the pin");
	hum = 0; noise = 200; run(WC_NONE, "no wire, a noisy pin");
	noise = 0; rest = 1023; run(WC_NONE, "no wire, the pin at its top (the radio without)");
	rest = 0; run(WC_NONE, "no wire, the pin at 0");
	rest = 470; lost = true; run(WC_UNKNOWN, "the sampler does not run: no warning"); lost = false;

	s_wc = WC_NOT_YET; s_wc_open = 0; level = 0;             /* it waits for the squelch, the app and the chip */
	int n = looks;
	state = RADIO_RX_OPEN; wc_look(true); state = RADIO_TX; wc_look(true); state = RADIO_RX; wc_look(false);
	s_tap = wc_tap; wc_look(true); s_tap = 0; regs[0x30] = 0; wc_look(true); regs[0x30] = 0xBFF1;
	assert(looks == n && s_wc == WC_NOT_YET);
	wc_look(true); assert(looks == n + 1 && s_wc == WC_NONE);      /* a key before the first tick that looks */
	wc_look(true); assert(looks == n + 1 && wc_tick(true) && !wc_tick(true));   /* once, and the title drawn once */
	n = looks;
	wc_open("P25", true); assert(!opened && s_wc == WC_NOT_YET);   /* an older system: the app looks, as above */
	newer = true; wc_open("P25", true); wc_look(true);
	assert(opened == 1 && looks == n && s_wc == WC_UNKNOWN && !wc_tick(true));   /* this one: it is asked, and the app does not look too */
	puts("wirecheck_host: all passed");
	return 0;
}
