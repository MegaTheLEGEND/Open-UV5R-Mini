/* PC test of web/examples/pin.c with a stand-in IO table and screen (tests/pin_host.py builds and runs it).
 *
 * The example is an app, so its behavior matters: enter claims PC6 as an input and starts the wire, MENU cycles input ->
 * output high -> output low -> input, the screen says what the pin is doing, and leave stops the wire and releases it.
 * The bug this catches: output low must not be displayed or sampled as if the pin were still an input.
 */
#include <stdio.h>
#include <string.h>
#include "app/userapp.h"
#include "board.h"

static char screen[512];
static bool feat_present = true, claim_ok = true, stream_ok = true;
static uint8_t claim_mode;
static uint16_t stream_rate;
static int claims, releases, streams, stops, reads, last_n, wrong_pin;
static int16_t last_value;

static void add(const char *s)
{
	size_t n = strlen(screen);

	while (*s && n + 1 < sizeof screen)
		screen[n++] = *s++;
	screen[n] = 0;
}

void ST7735S_FillRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint16_t color)
{
	(void)y; (void)w; (void)h; (void)color;
	if (x == 0)
		screen[0] = 0;
}
void UI_TitleBar(const char *title, const char *right) { add(title); add(right); }
uint8_t UI_PrintPadded(const char *str, uint8_t x, uint8_t y, uint16_t fg, uint16_t bg, uint8_t width)
{
	(void)x; (void)y; (void)fg; (void)bg; (void)width;
	add(str);
	return (uint8_t)strlen(str);
}
uint8_t UI_PrintString(const char *str, uint8_t x, uint8_t y, uint16_t fg, uint16_t bg, uint8_t scale)
{
	(void)x; (void)y; (void)fg; (void)bg; (void)scale;
	add(str);
	return (uint8_t)strlen(str);
}
char *APPS_PutInt(char *b, int v)
{
	sprintf(b, "%d", v);
	return b + strlen(b);
}

static bool claim(uint8_t pin, uint8_t mode)
{
	if (pin != PIN_WIRE)
		wrong_pin++;
	claims++;
	claim_mode = mode;
	return claim_ok;
}
static bool read_pin(uint8_t pin) { (void)pin; return false; }
static bool write_pin(uint8_t pin, bool high) { (void)pin; (void)high; return false; }
static void release(uint8_t pin) { if (pin != PIN_WIRE) wrong_pin++; releases++; }
static bool stream(uint8_t pin, uint16_t rate, int16_t *ring, uint32_t n)
{
	if (pin != PIN_WIRE || !ring || n != 32)
		wrong_pin++;
	streams++;
	stream_rate = rate;
	last_n = (int)n;
	ring[0] = 0;
	return stream_ok;
}
static int16_t analog_read(uint8_t pin) { if (pin != PIN_WIRE) wrong_pin++; reads++; return last_value++; }
static void analog_stop(void) { stops++; }

static IoFeature_t io = {
	sizeof io, IO_FEATURE_REV,
	claim, read_pin, write_pin, release,
	stream, analog_read, analog_stop,
};

const void *SYS_Feature(uint16_t id, uint16_t rev)
{
	return feat_present && id == SYS_FEATURE_IO && rev <= IO_FEATURE_REV ? &io : 0;
}

#include "../web/examples/pin.c"

static int fails;
static void ok(bool cond, const char *what)
{
	printf("%s %s\n", cond ? "ok  " : "FAIL", what);
	if (!cond)
		fails++;
}

static void reset(void)
{
	APP_USER.leave();
	screen[0] = 0;
	feat_present = true;
	claim_ok = true;
	stream_ok = true;
	claims = releases = streams = stops = reads = last_n = 0;
	claim_mode = 0xFF;
	stream_rate = 0;
	last_value = 7;
	io.size = sizeof io;
}

int main(void)
{
	/* a system without the table says so and claims nothing */
	reset();
	feat_present = false;
	APP_USER.enter();
	APP_USER.tick(true);
	ok(strstr(screen, "NO IO FEATURE") != 0 && claims == 0, "without SYS_FEATURE_IO: NO IO FEATURE, no claim");

	/* enter: PC6 is an input and the wire is running */
	reset();
	APP_USER.enter();
	ok(claims == 1 && claim_mode == IO_MODE_IN, "enter claims PC6 as an input");
	ok(streams == 1 && stream_rate == WIRE_RATE && last_n == 32, "enter starts the 24 kHz wire into the 32-sample ring");
	APP_USER.tick(true);
	ok(strstr(screen, "WIRE 7") != 0 && reads > 0, "an input shows the wire's last sample");

	/* MENU: input -> output high */
	APP_USER.key(KEY_MENU);
	ok(claims == 2 && releases == 1 && claim_mode == IO_MODE_OUT_HI, "MENU 1: the input is released, PC6 is output high");
	{
		int before = reads;

		APP_USER.tick(true);
		ok(strstr(screen, "OUTPUT HI") != 0 && reads == before, "output high is shown, not sampled as the wire");
	}

	/* MENU: output high -> output low; the audit's regression */
	APP_USER.key(KEY_MENU);
	ok(claims == 3 && releases == 2 && claim_mode == IO_MODE_OUT_LO, "MENU 2: PC6 is output low");
	{
		int before = reads;

		APP_USER.tick(true);
		ok(strstr(screen, "OUTPUT LO") != 0 && strstr(screen, "WIRE") == 0, "output low is shown as output low, not WIRE");
		ok(reads == before, "an output low pin is not sampled");
	}

	/* MENU: output low -> input; the wire starts again */
	APP_USER.key(KEY_MENU);
	ok(claims == 4 && releases == 3 && claim_mode == IO_MODE_IN && streams == 2, "MENU 3: back to input, the wire runs again");
	APP_USER.tick(true);
	ok(strstr(screen, "WIRE") != 0, "the input is displayed as the wire again");

	/* a refused claim says so and never starts the wire */
	reset();
	claim_ok = false;
	APP_USER.enter();
	APP_USER.tick(true);
	ok(strstr(screen, "PAD NOT AVAILABLE") != 0 && streams == 0, "a refused claim: PAD NOT AVAILABLE, no stream");

	/* the wire can be somebody else's: the pin is still the app's input, but there is no stream to show */
	reset();
	stream_ok = false;
	APP_USER.enter();
	APP_USER.tick(true);
	ok(strstr(screen, "NO WIRE") != 0 && strstr(screen, "WIRE 0") == 0 && streams == 1 && reads == 0,
	   "a refused wire stream: NO WIRE, never a fake WIRE 0");

	/* a short table is refused, as an older system's would be */
	reset();
	io.size = 4;
	APP_USER.enter();
	APP_USER.tick(true);
	ok(strstr(screen, "NO IO FEATURE") != 0 && claims == 0, "a table without analog_stop is not used");

	/* EXIT and leave: the wire stops and the pin is released */
	reset();
	APP_USER.enter();
	{
		int before_stops = stops, before_releases = releases;

		ok(APP_USER.key(KEY_ACT_EXIT) == APPS_EXIT, "EXIT asks the system to close the app");
		APP_USER.leave();
		ok(stops == before_stops + 1 && releases == before_releases + 1, "leave stops the wire and releases PC6");
	}
	ok(wrong_pin == 0, "every IO call names PC6");

	printf(fails ? "FAIL: %d\n" : "all ok\n", fails);
	return fails != 0;
}
