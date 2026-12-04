/* PC test of app/apptx.c with stand-in radio and FM transmitter layers (tests/leave_host.py builds and runs it).
 *
 * What it asserts:
 *  - an app that keys the radio and then goes (its leave() ends it, its leave() does nothing, it is evicted from the
 *    run slot, the power switch) leaves no transmission behind: TX off, the FM transmitter closed, the PA off;
 *  - the ceiling: an app's held transmission ends at 60, 15, 45 and 60 s with TX TIMEOUT 0, 1, 3 and 8, for the
 *    radio and for a keyed FM transmitter;
 *  - the ceiling is the app's only: the radio's own voice PTT, a DTMF sequence, a repeater tail and a call tone are
 *    not cut, whatever TX TIMEOUT says (that is the TX TIMEOUT's rule, in app.c, and unchanged);
 *  - the PA guard leaves a transmission alone, the radio's own or an app's in the background, and puts the PA off
 *    when one ended without RADIO_EndTx.
 *
 * The check that app.c calls the cleanup (app_leave, APP_Evicted, the tick) and what it counts as the app's is in
 * leave_host.py: app.c is the whole system and cannot be linked here. */
#include <stdio.h>
#include <string.h>
#include "app/apptx.h"
#include "app/apps.h"
#include "radio/radio.h"

static int fails;
static RadioState_t state;
static int pa_bias = -1, ends, closes;
static bool fmtx_open, fmtx_keyed;

void RADIO_EndTx(void) { ends++; state = RADIO_RX; pa_bias = 0; }
bool RADIO_StartTx(void) { state = RADIO_TX; pa_bias = 9; return true; }
RadioState_t RADIO_State(void) { return state; }
void BK4819_SetPa(uint8_t bias, uint8_t gain) { (void)gain; pa_bias = bias; }
bool FMTX_IsOpen(void) { return fmtx_open; }
bool FMTX_IsKeyed(void) { return fmtx_open && fmtx_keyed; }
void FMTX_Close(void) { closes++; fmtx_open = fmtx_keyed = false; }

static void ok(bool cond, const char *what)
{
	printf("%s %s\n", cond ? "ok  " : "FAIL", what);
	if (!cond)
		fails++;
}

static void enter(void) {}
static AppsResult_t key(KEY_Code_t k) { (void)k; return APPS_STAY; }
static AppsResult_t tick(bool full) { (void)full; return APPS_STAY; }
static void leave_none(void) {}
static void leave_unkeys(void) { RADIO_EndTx(); }
static void leave_rekeys(void) { RADIO_StartTx(); }

static const AppDef_t APP_LEAVE_NONE = { "NONE", enter, key, tick, leave_none, false, false, "", 0 };
static const AppDef_t APP_LEAVE_UNKEYS = { "UNKEYS", enter, key, tick, leave_unkeys, false, false, "", 0 };
static const AppDef_t APP_LEAVE_REKEYS = { "REKEYS", enter, key, tick, leave_rekeys, false, false, "", 0 };

/* exactly the sequence app.c's app_leave runs: the app's leave(), then the system's cleanup */
static void app_gone(const AppDef_t *a)
{
	a->leave();
	APPTX_End();
}

static void reset(void)
{
	state = RADIO_RX;
	pa_bias = -1;
	ends = closes = 0;
	fmtx_open = fmtx_keyed = false;
}

/* a transmission of one kind, for `ms`, through the tick as the system runs it */
static void hold(uint32_t ms, uint8_t tot, bool app_tx, bool *ended)
{
	for (uint32_t t = 0; t < ms; t++)
		if (APPTX_Tick(1, app_tx, tot))
			*ended = true;
}

int main(void)
{
	/* ---- (a) it leaves normally: its leave() ends the transmission itself */
	reset();
	state = RADIO_TX;
	pa_bias = 9;
	app_gone(&APP_LEAVE_UNKEYS);
	ok(state != RADIO_TX && pa_bias == 0, "(a) leave() that ends TX: TX off, PA off");

	/* ---- (b) its leave() does nothing at all */
	reset();
	state = RADIO_TX;
	pa_bias = 9;
	app_gone(&APP_LEAVE_NONE);
	ok(state != RADIO_TX && pa_bias == 0 && ends >= 1, "(b) leave() that does nothing: the system ends TX");

	/* ---- (c) it is evicted from the run slot (app.c APP_Evicted) */
	reset();
	state = RADIO_TX;
	pa_bias = 9;
	APPTX_End();
	ok(state != RADIO_TX && pa_bias == 0, "(c) evicted: TX off, PA off");

	/* ---- (d) the power switch: the system ends TX, then the app's leave() keys it again */
	reset();
	state = RADIO_TX;
	pa_bias = 9;
	RADIO_EndTx();
	app_gone(&APP_LEAVE_REKEYS);
	ok(state != RADIO_TX && pa_bias == 0, "(d) power switch, leave() keys again: the system ends it");

	/* ---- the FM transmitter: closed when the app that opened it goes */
	reset();
	fmtx_open = true;
	app_gone(&APP_LEAVE_NONE);
	ok(!fmtx_open && closes == 1, "the FM transmitter is closed after an app that left it open");

	/* ---- nothing to do: no app, nothing keyed */
	reset();
	APPTX_End();
	ok(state == RADIO_RX && closes == 0, "APPTX_End with nothing transmitting: no change");

	/* ---- the ceiling for an app's transmission, with TX TIMEOUT 0, 1, 3 and 8 */
	{
		static const struct { uint8_t tot; uint32_t ms; } C[] = { { 0, 60000 }, { 1, 15000 }, { 3, 45000 }, { 8, 60000 } };
		char what[80];

		for (unsigned i = 0; i < sizeof C / sizeof C[0]; i++) {
			bool ended = false;

			reset();
			state = RADIO_TX;
			pa_bias = 9;
			hold(200000, C[i].tot, true, &ended);
			snprintf(what, sizeof what, "ceiling, TX TIMEOUT %u: a keyed app ends at %u ms", C[i].tot, C[i].ms);
			ok(ended && state != RADIO_TX && pa_bias == 0, what);
			snprintf(what, sizeof what, "ceiling, TX TIMEOUT %u: the number", C[i].tot);
			ok(APPTX_CeilingMs(C[i].tot) == C[i].ms, what);

			ended = false;
			reset();
			fmtx_open = fmtx_keyed = true;
			hold(200000, C[i].tot, true, &ended);
			snprintf(what, sizeof what, "ceiling, TX TIMEOUT %u: a keyed FM transmitter ends at %u ms", C[i].tot, C[i].ms);
			ok(ended && !fmtx_open && closes == 1, what);
		}
	}

	/* ---- the radio's own transmissions are the TX TIMEOUT's, not the ceiling's: never cut here */
	{
		/* voice PTT at every setting: this is the one the first version of the ceiling cut at 60 s */
		static const uint8_t TOT[] = { 0, 4, 12 };
		char what[80];
		bool ended;

		for (unsigned t = 0; t < sizeof TOT / sizeof TOT[0]; t++) {
			ended = false;
			reset();
			state = RADIO_TX;
			pa_bias = 9;
			hold(200000, TOT[t], false, &ended);
			snprintf(what, sizeof what, "voice PTT, TX TIMEOUT %u: not cut at 200 s, TX on, PA keyed", TOT[t]);
			ok(!ended && state == RADIO_TX && pa_bias == 9, what);
		}

		/* and the other three, which reach the ceiling the same way (the radio's, not the app's) */
		static const char *const WHAT[] = { "a DTMF sequence", "a repeater tail", "a call tone" };

		for (unsigned k = 0; k < sizeof WHAT / sizeof WHAT[0]; k++) {
			ended = false;
			reset();
			state = RADIO_TX;
			pa_bias = 9;
			hold(200000, 12, false, &ended);
			snprintf(what, sizeof what, "%s, TX TIMEOUT 12: not cut at 200 s, TX on, PA keyed", WHAT[k]);
			ok(!ended && state == RADIO_TX && pa_bias == 9, what);
		}
	}

	/* ---- a receiver's broadcast (the FM radio app) is not a keyed transmission: it is not cut */
	{
		bool ended = false;

		reset();
		fmtx_open = true;
		hold(300000, 0, true, &ended);
		ok(!ended && fmtx_open, "an FM broadcast is not cut by the ceiling");
	}

	/* ---- the keyed time starts again when the key goes up */
	{
		bool ended = false;

		reset();
		fmtx_open = true;
		fmtx_keyed = true;
		hold(30000, 0, true, &ended);
		fmtx_keyed = false;
		hold(1000, 0, true, &ended);
		fmtx_keyed = true;
		hold(30000, 0, true, &ended);
		ok(!ended, "the ceiling counts keyed time, not time since the first key");
	}

	/* ---- an app that used 59 s, leaves, and another keys: its own 60 s, not 1 */
	{
		bool ended = false;

		reset();
		state = RADIO_TX;
		pa_bias = 9;
		hold(59000, 0, true, &ended);
		APPTX_End();                     /* the app goes: its leave() is wrong, the system ends it */
		ok(!ended && state == RADIO_RX, "59 s of an app's transmission ends with the app");
		ended = false;
		state = RADIO_TX;
		hold(59000, 0, true, &ended);
		ok(!ended, "the next app's transmission starts its own ceiling");
	}

	/* ---- the PA guard: the radio's own transmission and an app's in the background are left alone */
	reset();
	state = RADIO_TX;
	pa_bias = 9;
	for (int i = 0; i < 100; i++)
		APPTX_Guard();
	ok(state == RADIO_TX && pa_bias == 9, "the PA guard does not cut a transmission that is there");
	state = RADIO_RX;
	APPTX_Guard();
	ok(pa_bias == 0, "the PA guard puts the PA off when the transmission ended without RADIO_EndTx");
	state = RADIO_TX;
	pa_bias = 9;
	APPTX_Guard();
	APPTX_Guard();
	ok(pa_bias == 9, "the PA guard does not key or unkey twice");

	printf(fails ? "FAIL: %d\n" : "all ok\n", fails);
	return fails != 0;
}
