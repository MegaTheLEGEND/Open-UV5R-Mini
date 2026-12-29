/* PC test of the pin, analog and clock broker (app/io.c), and of the tables an app is handed
 * (tests/io_host.py builds and runs it).
 *
 * What it asserts:
 *  - the production boot guard configures PC6 as an input with no pulls before any app;
 *  - every pin of every port bit is refused but PC6, and no refused pin is configured;
 *  - PC6: an input claim, read, write refused; an output claim drives; release and leave put it back to an input with
 *    no pulls; a second claim is refused;
 *  - a background app's tick claims, writes, samples and changes nothing;
 *  - the analog stream: only PC6, not the battery channel, only 24000 Hz, only into a ring that holds a block, refused when the wire is
 *    busy or the pin is an output; it fills the app's ring in order (and wraps), reads the last sample, and stops;
 *  - the clock: level 2 refused; level 1 refused while a Bluetooth link is up, while programming and while an update
 *    runs; otherwise it fast-forwards the clock and the tick rate, and leaving puts both back;
 *  - the layout an app reads is pinned, and the tables are the ones SYS_Feature hands out (the release step wrote them). */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "app/io.h"
#include "board.h"
#include "driver/adc.h"
#include "driver/gpio.h"
#include "driver/wire.h"

extern GPIO_Port_t io_host_ports[4];   /* the production host path's ordinary-memory GPIO ports */

static int fails;
static void ok(bool cond, const char *what)
{
	printf("%s %s\n", cond ? "ok  " : "FAIL", what);
	if (!cond)
		fails++;
}

/* the GPIO the broker configures, recorded */
static uint8_t s_mode[64];
static unsigned s_cfg;
void IO_HostConfig(uint8_t pin, uint8_t mode)
{
	if (pin < sizeof s_mode)
		s_mode[pin] = mode;
	s_cfg++;
}
static bool s_level[64];
bool IO_HostRead(uint8_t pin) { return pin < sizeof s_level && s_level[pin]; }
static unsigned s_low, s_high;
void IO_HostWrite(uint8_t pin, bool high)
{
	(void)pin;
	if (high)
		s_high++;
	else
		s_low++;
}

/* the wire, captured */
static WireTap_t s_tap;
static void tap_dummy(const int16_t *x, uint32_t n) { (void)x; (void)n; }
static unsigned s_starts, s_stops;
bool WIRE_StartRx(WireTap_t tap)
{
	if (s_tap)
		return false;                  /* somebody else has it */
	s_tap = tap;
	s_starts++;
	return true;
}
void WIRE_Stop(void) { s_tap = 0; s_stops++; }
bool WIRE_On(void) { return s_tap != 0; }
uint32_t WIRE_Count(void) { return 0; }
uint32_t WIRE_Filled(void) { return 0; }
void (*volatile gWireAfter)(void);
bool WIRE_Pause(void) { return false; }
void WIRE_Resume(bool was) { (void)was; }

/* the clock, and what refuses it */
static unsigned s_fast, s_back;
static uint32_t s_tps;
static bool s_is_fast, s_leave;
void FMRX_ClockFast(void) { s_fast++; if (!s_leave) s_is_fast = true; }
bool FMRX_ClockIsFast(void) { return s_is_fast; }
void FMRX_ClockBack(void) { s_back++; s_is_fast = false; }
void SYSTEM_SetTicksPerSec(uint32_t tps) { s_tps = tps; }
static bool s_bt, s_prog, s_upd;
bool BT_IsConnected(void) { return s_bt; }
bool PROGRAM_Busy(void) { return s_prog; }
bool UPD_Busy(void) { return s_upd; }

int main(void)
{
	static int app_a, app_b;
	(void)app_b;

	/* power-on, before any app: the production boot guard leaves PC6 an input with no pulls */
	s_mode[PIN_WIRE] = 0xFFu;
	{
		unsigned cfg0 = s_cfg;
		GPIO_Port_t *p = &io_host_ports[PIN_WIRE >> 4];
		uint32_t m = GPIO_PIN_TO_BIT(PIN_WIRE);

		p->DIR = 0;
		p->PU = p->PD = p->DIE = m;    /* a wrong configuration the guard must clear */
		IO_BootGuard();
		ok(s_mode[PIN_WIRE] == IO_MODE_IN && s_cfg == cfg0 + 1, "boot guard: PC6 is an input, configured once, before any app");
		ok((p->DIR & m) && !(p->PU & m) && !(p->PD & m) && !(p->DIE & m),
		   "boot guard: PC6 has no pull-up, no pull-down and no digital input");
	}

	/* open: every pin of every port bit is refused but one, and refused pins are never configured */
	IO_Open(&app_a);
	{
		unsigned allowed = 0;
		uint8_t allowed_pin = 0xFFu;
		unsigned cfg0 = s_cfg;

		for (uint8_t pin = 0; pin < 64; pin++) {
			if (IO_Claim(pin, IO_MODE_IN)) {
				allowed++;
				allowed_pin = pin;
			}
		}
		ok(allowed == 1, "only one pin can be claimed");
		ok(allowed_pin == PIN_WIRE, "and it is PC6 (the one measured free)");
		ok(s_cfg == cfg0 + 1, "a refused pin is not configured at all");
	}
	{
		const uint8_t refused[] = { PIN_BK4819_SCK, PIN_BK4819_SDATA, PIN_BK4819_SCN, PIN_XF_CS, PIN_LCD_CS,
		                            PIN_KEY_ROW0, PIN_KEY_COL3, PIN_PTT, PIN_PTT2, PIN_POWER_HOLD,
		                            PIN_POWER_SENSE, PIN_RX_FRONT, PIN_SPEAKER_AMP };
		bool all = true;
		for (unsigned i = 0; i < sizeof refused / sizeof refused[0]; i++)
			all = all && !IO_Claim(refused[i], IO_MODE_IN);
		ok(all, "the power, PTT, flash, chip bus, LCD and keypad pins are refused");
	}
	IO_Claim(PIN_WIRE, IO_MODE_IN);
	IO_Release(PIN_WIRE);

	/* PC6: a second claim, an input claim, read, write refused */
	ok(IO_Claim(PIN_WIRE, IO_MODE_IN), "PC6: an input claim");
	ok(s_mode[PIN_WIRE] == IO_MODE_IN, "PC6: configured as an input with no pulls");
	ok(!IO_Claim(PIN_WIRE, IO_MODE_OUT_HI), "PC6: a second claim is refused");
	s_level[PIN_WIRE] = true;
	ok(IO_Read(PIN_WIRE), "PC6: read follows the pin");
	ok(!IO_Write(PIN_WIRE, true), "PC6: write is refused to an input");
	IO_Release(PIN_WIRE);
	ok(s_mode[PIN_WIRE] == IO_MODE_IN && !IO_Read(PIN_WIRE), "PC6: release puts it back to an input");

	{
		s_tap = tap_dummy;               /* somebody else's wire (FM, AUDIO LINK) has PC6 */
		ok(!IO_Claim(PIN_WIRE, IO_MODE_OUT_LO), "PC6: an output claim is refused while the wire runs");
		s_tap = 0;
	}
	ok(IO_Claim(PIN_WIRE, IO_MODE_OUT_HI), "PC6: an output claim");
	ok(s_mode[PIN_WIRE] == IO_MODE_OUT_HI, "PC6: configured as output high");
	ok(IO_Write(PIN_WIRE, false) && s_low == 1, "PC6: a write drives it low");
	ok(IO_Write(PIN_WIRE, true) && s_high == 1, "PC6: a write drives it high");
	IO_Release(PIN_WIRE);
	ok(s_mode[PIN_WIRE] == IO_MODE_IN, "PC6: release restores the input");

	/* a background app's tick has nothing */
	IO_Foreground(false);
	ok(!IO_Claim(PIN_WIRE, IO_MODE_IN), "background: no claim");
	ok(!IO_AnalogStream(PIN_WIRE, WIRE_RATE, (int16_t[32]){ 0 }, 32), "background: no stream");
	ok(!PERF_Set(1) && s_fast == 0, "background: no fast clock");
	IO_Foreground(true);
#if PERF_FAST_MEASURED
	ok(PERF_Set(1), "the open app's tick may have the fast clock");
	ok(s_fast == 1 && s_tps == 2500000u, "level 1 fast-forwards the clock and sets the tick rate");
	ok(PERF_Level() == 1, "level says 1");
	ok(!IO_AnalogStream(PIN_WIRE, WIRE_RATE, (int16_t[32]){ 0 }, 32), "the wire is refused while the clock is fast");
	ok(PERF_Set(0) && s_back == 1 && s_tps == 0, "level 0 puts the clock and the rate back");
#else
	ok(!PERF_Set(1), "level 1 is refused in this build: the timer's rate under the fast clock is not measured");
	ok(PERF_Level() == 0, "level says 0");
	ok(PERF_Set(0) && s_back == 0, "level 0 is the system's own and needs no change");
#endif
	ok(!PERF_Set(2), "there is no level 2");
#if PERF_FAST_MEASURED
	s_leave = true;                     /* a build whose clock_fast leaves the clock alone */
	ok(!PERF_Set(1), "level 1 is refused when the clock did not switch");
	s_leave = false;
	PERF_Set(0);

	/* refusals while the link, the cable or an update runs */
	{
		const char *why[3] = { "a Bluetooth link", "programming", "an update" };
		bool *which[3] = { &s_bt, &s_prog, &s_upd };
		for (unsigned i = 0; i < 3; i++) {
			*which[i] = true;
			ok(!PERF_Set(1), why[i]);
			*which[i] = false;
		}
	}
#endif

	/* the wire: refused for what it is not, in order and wrapping for what it is */
	ok(!IO_AnalogStream(PIN_BK4819_SCK, WIRE_RATE, (int16_t[32]){ 0 }, 32), "analog: only PC6");
	ok(!IO_AnalogStream(ADC_CH_BATTERY, WIRE_RATE, (int16_t[32]){ 0 }, 32), "analog: the battery channel is not here (BATTERY_* only)");
	ok(!IO_AnalogStream(PIN_WIRE, 8000u, (int16_t[32]){ 0 }, 32), "analog: only the wire's 24000 Hz");
	ok(!IO_AnalogStream(PIN_WIRE, WIRE_RATE, 0, 32), "analog: no ring, no stream");
	ok(!IO_AnalogStream(PIN_WIRE, WIRE_RATE, (int16_t[8]){ 0 }, 8), "analog: a ring that cannot hold a block is refused");
	{
		static int16_t ring[32];
		int16_t blk[32];
		for (unsigned i = 0; i < 32; i++)
			blk[i] = (int16_t)(i - 16);
		ok(IO_AnalogStream(PIN_WIRE, WIRE_RATE, ring, 32), "analog: PC6 at 24000 Hz into a 32-sample ring");
		ok(s_starts == 1 && WIRE_On(), "analog: the wire is running");
		if (s_tap)
			s_tap(blk, 32);
		ok(s_tap && ring[0] == -16 && ring[31] == 15, "analog: the block lands in the ring in order");
		ok(s_tap && IO_AnalogRead(PIN_WIRE) == 15, "analog: read is the last sample");
		ok(!IO_AnalogStream(PIN_WIRE, WIRE_RATE, ring, 32), "analog: a second stream is refused");
		ok(!IO_Claim(PIN_WIRE, IO_MODE_OUT_HI), "analog: the pin cannot be an output while it samples");
		{
			int16_t big[40];
			for (unsigned i = 0; i < 40; i++)
				big[i] = (int16_t)(100 + i);
			if (s_tap)
				s_tap(big, 40);        /* 40 into 32: the newest 32, wrapped */
			ok(ring[0] == 132 && ring[7] == 139 && ring[8] == 108 && ring[31] == 131,
			   "analog: the ring wraps and keeps the newest samples");
			ok(IO_AnalogRead(PIN_WIRE) == 139, "analog: read follows the wrap");
		}
		IO_AnalogStop();
		ok(!WIRE_On() && s_stops == 1, "analog: stop stops the wire");
		ok(IO_AnalogRead(PIN_WIRE) == 0, "analog: read is 0 after stop");
	}
	/* programming/update/picture: the radio's, and the app stays open to claim again */
	ok(IO_Claim(PIN_WIRE, IO_MODE_OUT_HI), "link taken: an output claim before it");
	IO_LinkTaken();
	ok(s_mode[PIN_WIRE] == IO_MODE_IN, "link taken: PC6 is an input again");
	ok(!IO_Write(PIN_WIRE, true), "link taken: the claim is gone");
	ok(IO_Claim(PIN_WIRE, IO_MODE_IN), "link taken: the app may claim again");
	IO_Release(PIN_WIRE);
	{
		static int16_t ring[32];
		ok(IO_AnalogStream(PIN_WIRE, WIRE_RATE, ring, 32), "link taken: a stream before it");
		IO_LinkTaken();
		ok(!WIRE_On(), "link taken: the stream is stopped");
	}

	/* an output claim refuses the wire, and the wire refuses the claim */
	{
		static int16_t ring[32];
		ok(IO_Claim(PIN_WIRE, IO_MODE_OUT_LO), "analog: an output claim on PC6");
		ok(!IO_AnalogStream(PIN_WIRE, WIRE_RATE, ring, 32), "analog: refused while the app drives the pin");
		IO_Release(PIN_WIRE);
		ok(IO_AnalogStream(PIN_WIRE, WIRE_RATE, ring, 32), "analog: after the release");
		IO_AnalogStop();
	}

	/* leaving: the pin, the wire and the clock all go back; another app's end is not this one's */
	ok(IO_Claim(PIN_WIRE, IO_MODE_IN), "reset: a claim before it");
	s_level[PIN_WIRE] = true;
	IO_Reset(&app_b);                  /* not this app's: nothing */
	ok(IO_Read(PIN_WIRE), "reset: another app's does not end this one");
	PERF_Set(1);
	IO_Reset(&app_a);
	ok(s_mode[PIN_WIRE] == IO_MODE_IN, "reset: PC6 is an input again");
	ok(!IO_Read(PIN_WIRE) && !IO_Write(PIN_WIRE, true), "reset: the claim is gone");
#if PERF_FAST_MEASURED
	ok(s_back == 2 && s_tps == 0, "reset: the clock is the system's again");
#else
	ok(s_tps == 0, "reset: the tick rate is the system's again");
#endif
	ok(!IO_Claim(PIN_WIRE, IO_MODE_IN), "reset: nothing can be claimed without an open app");
	ok(!PERF_Set(1), "reset: nor the clock");

	printf("%s: %d failed\n", fails ? "FAIL" : "ok", fails);
	return fails ? 1 : 0;
}
