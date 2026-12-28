/* The WIRE TEST app (tests/wiretone_app.c) with a made-up radio chip and wire: python tests/wiretone_host.py */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "wiretone_app.c"

static uint16_t regs[128], was[128];
static WireTap_t s_tap;
static double t, level, cross, hum, noise, cut;           /* converter steps */
static RadioState_t state = RADIO_RX;
static char rows[10][32];
static bool lost;
uint32_t gAppsUptimeMs;

void BK4819_WriteRegister(uint8_t r, uint16_t v)
{
	assert(!(r == 0x30 && (v & 0x00FCu)));               /* no PLL, VCO, PA or microphone bit: nothing transmitted */
	assert(r != 0x33 && r != 0x36 && r != 0x38 && r != 0x39);
	regs[r] = v;
}
uint16_t BK4819_ReadRegister(uint8_t r) { return regs[r]; }
void RADIO_Apply(void) { assert(regs[0x30] == 0 && regs[0x70] == 0); regs[0x30] = 0xBFF1; }
RadioState_t RADIO_State(void) { return state; }
bool WIRE_Start(WireTap_t f) { if (s_tap) return false; s_tap = f; return true; }
void WIRE_Stop(void) { s_tap = 0; }
void SYSTEM_DelayMs(uint32_t ms)
{
	int16_t x[24];
	gAppsUptimeMs += ms;
	for (; ms; ms--) {
		for (int i = 0; i < 24; i++, t += 1 / 24000.0) {
			double hz = regs[0x71] / 10.32444, v = 470 + hum * sin(2 * M_PI * 60 * t) + noise * (rand() / (double)RAND_MAX * 2 - 1);
			if (regs[0x30] == 0x0302 && !(regs[0x50] & 0x8000u) && (regs[0x70] & 0x8000u) && (regs[0x47] & 0x0F00u) == 0x0300u)
				v += (level + cross) * (hz > cut ? 1 : hz / cut * .01) * sin(2 * M_PI * hz * t);
			x[i] = (int16_t)(((int)floor(v + .5) - 512) * 16);
		}
		if (s_tap && !lost)
			s_tap(x, 24);
	}
}
void MON_Line(const char *s) { if (getenv("SHOW")) puts(s); }
char *APPS_PutInt(char *o, int v) { return o + sprintf(o, "%d", v); }
void ST7735S_FillRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint16_t c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
void UI_TitleBar(const char *a, const char *b) { (void)a; (void)b; }
uint8_t UI_PrintPadded(const char *s, uint8_t x, uint8_t y, uint16_t c, uint16_t bg, uint8_t n)
{
	(void)x; (void)c; (void)bg;
	assert(strlen(s) <= n);
	strcpy(rows[(y - 16) / 11], s);
	return 0;
}

static void run(const char *want, const char *what)
{
	for (int i = 0; i < 400; i++) {
		gAppsUptimeMs += 10;
		tick(i == 0);
	}
	if (getenv("SHOW"))
		for (int i = 0; i < 10; i++) puts(rows[i]);
	printf("%-40s %s\n", what, rows[0]);
	assert(!strcmp(rows[0], want));
	was[0x30] = 0xBFF1;
	assert(!memcmp(regs, was, sizeof regs) || regs[0x71] == was[0x71]);
	for (int r = 0; r < 128; r++) assert(regs[r] == was[r]);
}

int main(void)
{
	regs[0x30] = 0xBFF1; regs[0x47] = 0x6042; regs[0x48] = 0xB2BF; regs[0x2B] = 0x0100; regs[0x50] = 0x3B20; regs[0x71] = 0x1234;
	memcpy(was, regs, sizeof regs);
	level = 100; noise = 1; enter(); run("TONE HEARD: WIRE", "a wire");
	assert(abs(s_on[2] - 1000) < 30 && s_off[2] < 5);     /* 100 steps, shown as 100.0 */
	cut = 300; key(KEY_ACT_MENU); run("TONE HEARD: WIRE", "a chip that has no low tones");
	assert(!heard(0) && !heard(2) && heard(5) && heard(6));
	cut = 0; level = 5; hum = 40; key(KEY_ACT_MENU); run("TONE HEARD: WIRE", "a weak tone in the mains' hum");
	level = 0; key(KEY_ACT_MENU); run("NO TONE: NO WIRE?", "no wire, hum on the pin");
	hum = 0; noise = 200; key(KEY_ACT_MENU); run("NO TONE: NO WIRE?", "no wire, a noisy pin");
	noise = 1; cross = 1; key(KEY_ACT_MENU); run("NO TONE: NO WIRE?", "no wire, one step of tone beside it");
	cross = 0; level = 100; state = RADIO_RX_OPEN; key(KEY_ACT_MENU); run("CLOSE THE SQUELCH", "squelch open: no tone");
	assert(s_at == 0);
	state = RADIO_RX; run("TONE HEARD: WIRE", "and closed again");
	regs[0x30] = was[0x30] = 0; key(KEY_ACT_MENU);
	for (int i = 0; i < 100; i++) { gAppsUptimeMs += 10; tick(false); }
	assert(!strcmp(rows[0], "RADIO CHIP IS OFF") && !regs[0x30]);
	regs[0x30] = 0xBFF1; lost = true; key(KEY_ACT_MENU); run("NO SAMPLES", "no samples");
	assert(key(KEY_ACT_EXIT) == APPS_EXIT);
	leave();
	puts("wiretone_host: all passed");
	return 0;
}
