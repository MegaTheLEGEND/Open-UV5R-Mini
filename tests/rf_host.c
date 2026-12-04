/* PC test of guarded RF (app/rf.c): grants, every refusal, the takeover, timeouts, restore and residue.
 * tests/rf_host.py builds and runs it, and builds the mutation: no APP_RF predicate must fail it. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "app/rf.h"
#include "module/loader.h"
#include "radio/radio.h"

static int fails;
static void ok(bool c, const char *w)
{
	printf("%s %s\n", c ? "ok  " : "FAIL", w);
	if (!c)
		fails++;
}

Vfo_t gVfo;
uint32_t gAppsUptimeMs;
static bool s_allowed, s_prog, s_upd, s_rem, s_io;
static unsigned s_apply, s_start, s_end, s_beep, s_cancel, s_monitor;
static RadioState_t s_state;

bool MODULES_RfAllowed(const AppDef_t *def) { return s_allowed && def != 0; }
bool PROGRAM_Busy(void) { return s_prog; }
bool UPD_Busy(void) { return s_upd; }
bool REMSET_Busy(void) { return s_rem; }
bool IO_Conflicting(void) { return s_io; }
RadioState_t RADIO_State(void) { return s_state; }
const char *RADIO_TxRefusalAt(uint32_t f) { return f == 999u ? "NO TX PATH HERE" : 0; }
void RADIO_Apply(void) { s_apply++; }
bool RADIO_StartTx(void) { s_start++; s_state = RADIO_TX; return true; }
void RADIO_EndTx(void) { s_end++; s_state = RADIO_RX; }
void RADIO_Beep(uint16_t hz, uint16_t ms) { (void)hz; (void)ms; s_beep++; }
void RADIO_BeepCancel(void) { s_cancel++; }
void RADIO_Monitor(bool on) { if (!on) s_monitor++; }

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	static int app_a, app_b;
	uint8_t h;
	(void)app_b;

	ok(!RF_Request(14500000u, 0, 0, 1000u), "no app: refused");
	ok(!strcmp(RF_Why(), "NO APP"), "no app: the reason");
	RF_Open(&app_a);
	ok(!RF_Request(14500000u, 0, 0, 1000u), "undeclared RF: refused");
	ok(!strcmp(RF_Why(), "NOT APP_RF"), "undeclared RF: the reason");
	s_allowed = true;
	ok(!RF_Request(14500000u, 1, 0, 1000u) && !strcmp(RF_Why(), "POWER UNDECIDED"), "power: refused");
	ok(!RF_Request(14500000u, 0, 2, 1000u) && !strcmp(RF_Why(), "MODE UNDECIDED"), "mode: refused");
	ok(!RF_Request(14500000u, 0, 0, 0) && !strcmp(RF_Why(), "TIME UNDECIDED"), "no time: refused");
	ok(!RF_Request(14500000u, 0, 0, 60001u) && !strcmp(RF_Why(), "TIME UNDECIDED"), "past the ceiling: refused");
	ok(!RF_Request(999u, 0, 0, 1000u) && !strcmp(RF_Why(), "BAND REFUSED"), "the radio's band refusal: refused");
	s_prog = true;
	ok(!RF_Request(14500000u, 0, 0, 1000u) && !strcmp(RF_Why(), "CORE HAS RADIO"), "programming: refused");
	s_prog = false;
	s_io = true;
	ok(!RF_Request(14500000u, 0, 0, 1000u) && !strcmp(RF_Why(), "PIN OR WIRE HELD"), "pin/wire held: refused");
	s_io = false;
	s_state = RADIO_TX;
	ok(!RF_Request(14500000u, 0, 0, 1000u) && !strcmp(RF_Why(), "RADIO HELD"), "radio already keyed: refused");
	s_state = RADIO_RX;

	gVfo.freq = 43350000u;
	h = RF_Request(14500000u, 0, 0, 1000u);
	ok(h == 1, "declared RF: granted a handle");
	ok(!RF_Request(14550000u, 0, 0, 1000u) && !strcmp(RF_Why(), "RADIO HELD"), "a second request: refused");
	ok(RF_Prepare(h), "prepare: tuned and ready");
	ok(s_apply == 1 && gVfo.freq == 14500000u, "prepare: the app's frequency");
	ok(RF_Key(h, true) && s_start == 1, "key: the radio transmits");
	gAppsUptimeMs = 1001u;
	RF_Tick();
	ok(s_end == 1 && s_state == RADIO_RX, "deadline: back to receive");
	ok(!strcmp(RF_Why(), "TIMEOUT"), "deadline: the reason");
	ok(gVfo.freq == 14500000u, "deadline: listening where the app asked, ready to key again");
	ok(RF_Prepare(h) && RF_Key(h, true), "key again after the timeout");
	RF_LinkTaken();
	ok(s_end == 2 && s_state == RADIO_RX, "link taken: back to receive");
	ok(!strcmp(RF_Why(), "RADIO TAKEN"), "link taken: the reason");

	h = RF_Request(14500000u, 0, 0, 2000u);
	ok(h && RF_Prepare(h) && RF_Key(h, true), "a session for the leave cases");
	RF_Reset(&app_b);
	ok(s_state == RADIO_TX, "another app's end: not this one");
	RF_Reset(&app_a);
	ok(s_end == 3 && s_state == RADIO_RX && gVfo.freq == 43350000u, "leave/evict/power: receive, frequency back");
	ok(!RF_Request(14500000u, 0, 0, 1000u) && !strcmp(RF_Why(), "NO APP"), "closed: refused");

	RF_Open(&app_a);
	ok(RF_Overlay(0) && s_monitor == 1, "overlay off: no held squelch");
	ok(!RF_Overlay(1) && !strcmp(RF_Why(), "OVERLAY UNDECIDED"), "overlay on: refused, no residue");
	ok(RF_Sidetone(700u, 100u) && s_beep == 1, "sidetone: beep");
	RF_Cancel();
	ok(s_cancel == 1, "cancel: the beep primitive's cancel");
	ok(!RF_Sidetone(100u, 10u) && !strcmp(RF_Why(), "TONE UNDECIDED"), "out of range: refused");
	ok(RF_Session(false), "session off: true");
	ok(!RF_Session(true) && !strcmp(RF_Why(), "TIME UNDECIDED"), "session on: refused (timing not measured)");
	ok(RF_Why() != 0, "every refusal has a reason");

	printf("%s: %d failed\n", fails ? "FAIL" : "ok", fails);
	return fails ? 1 : 0;
}
