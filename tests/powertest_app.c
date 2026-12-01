// POWER TEST: what the power-hold latch (PB10) does, tried on the radio, and how low the battery goes. For the bench: the charger and the
// cable out. Not one of the site's apps: open this file on the Make an app page, build and install (docs/MAKE-APPS.md).
//
//   1 LATCH      low for 5, 20, 100, 500 and 2000 ms with the switch on, then high again. Does the power go?
//   2 SWITCH     low for 15 s, and the switch is turned off meanwhile. Does the switch cut the power with no firmware's help?
//   3 HANG       as a power-off whose power doesn't go: low, then a loop that doesn't clear the watchdog. Does it restart? After 9 s it gives
//                up and puts the latch back.
//   5 STAY ON    the latch stays high after the switch is turned off, 60 s at most. Switched on again within that: the radio goes on.
//   4 RUNDOWN    the lowest voltage and the time until the radio is flat. It only looks: nothing is switched off.
//
// What happened is kept as bits cleared one by one in the external flash (nothing is erased, so the power may go at any moment), and shown
// when the app is opened again. 0 twice wipes it: that does erase (the block with the radio's name), so only above 7.0 V.
#include "app/userapp.h"
#include "board.h"
#include "driver/extflash.h"
#include "driver/gpio.h"
#include "driver/crash.h"

#define APP_VERSION "1.1"
#define APP_WARN "Bench test: it drops the radio's power latch. Charger and cable out."

#define REC   (STORE_LO + 32u * 60u)      // three records, after the name's and AES TEXT's: the marks, the voltages, the time
#define VOLTS (REC + 32u)                 // bit n: 4.00 V + n x 20 mV was seen
#define TIME  (REC + 64u)                 // bit n: n + 1 times ten minutes of RUNDOWN

enum {                                    // marks: bit numbers
	M_OURS = 0,
	M_L_START = 8, M_L_OK = 16,           // 1: five steps each
	M_S_START = 24, M_S_SEEN, M_S_100, M_S_500, M_S_2000, M_S_NOBODY,
	M_H_START = 32, M_H_END, M_H_ALIVE = 40,   // 3: alive after 0.5, 1.0 ... 8.5 s
	M_SELF = 64, M_NOT = 72,              // + test: it came back by itself / it did not
	M_K_OFF = 80, M_K_BACK, M_K_ALIVE = 88   // 5: switched off; on again; alive 5, 10 ... 60 s after the switch
};
enum { P_LIST, P_ASK, P_COUNT, P_RUN, P_WIPE, P_BACK };

static const uint16_t MS[5] = { 5, 20, 100, 500, 2000 };
static uint8_t  s_mark[32];
static uint8_t  s_page, s_test;
static bool     s_redraw, s_fail, s_mine;
static uint32_t s_at, s_next, s_part;
static uint16_t s_low;                    // the lowest voltage kept, mV
static int      s_tens;

static void latch(bool on) { GPIO_Write(PIN_POWER_HOLD, on); }
static bool switch_off(void) { return GPIO_CheckBit(PIN_POWER_SENSE); }
static bool is(int m) { return !(s_mark[m >> 3] & 1u << (m & 7)); }

static void clear_bit(uint32_t rec, int n)
{
	uint8_t b;

	EXTFLASH_Read(rec + (uint32_t)(n >> 3), &b, 1);
	if (!(b & 1u << (n & 7)))
		return;
	b = (uint8_t)(b & ~(1u << (n & 7)));
	if (EXTFLASH_Program(rec + (uint32_t)(n >> 3), &b, 1))
		s_fail = true;
}

static void mark(int m)
{
	clear_bit(REC, m);
	s_mark[m >> 3] = (uint8_t)(s_mark[m >> 3] & ~(1u << (m & 7)));
}

static bool blank(const uint8_t *r)
{
	for (int i = 0; i < 32; i++)
		if (r[i] != 0xFF)
			return false;
	return true;
}

static void load(void)
{
	uint8_t r[32];

	EXTFLASH_Read(REC, s_mark, 32);
	s_mine = gAppsFlashOk && s_mark[0] == 0xFE;
	if (!s_mine && gAppsFlashOk && blank(s_mark)) {     // the first time: the place is empty
		uint8_t a[32], b[32];
		EXTFLASH_Read(VOLTS, a, 32);
		EXTFLASH_Read(TIME, b, 32);
		if (blank(a) && blank(b)) {
			s_fail = false;
			mark(M_OURS);
			s_mine = !s_fail;
		}
	}
	s_low = 0;
	s_tens = 0;
	EXTFLASH_Read(VOLTS, r, 32);
	for (int i = 255; i >= 0; i--)
		if (!(r[i >> 3] & 1u << (i & 7)))
			s_low = (uint16_t)(4000 + 20 * i);
	EXTFLASH_Read(TIME, r, 32);
	while (s_tens < 256 && !(r[s_tens >> 3] & 1u << (s_tens & 7)))
		s_tens++;
}

// ------------------------------------------------------------------ what the marks say
static int latch_cut(void)                // the step the power went in, -1: in none
{
	for (int i = 0; i < 5; i++)
		if (is(M_L_START + i) && !is(M_L_OK + i))
			return i;
	return -1;
}
static bool latch_held(void) { return is(M_L_OK + 4); }       // all five went by
static bool ended(int t)                  // test t stopped in the middle: the power went or the radio restarted
{
	if (t == 0)
		return latch_cut() >= 0;
	if (t == 1)
		return is(M_S_START) && !is(M_S_2000) && !is(M_S_NOBODY);
	return is(M_H_START) && !is(M_H_END);
}
static bool done(int t) { return t == 0 ? latch_held() : t == 1 ? is(M_S_START) : is(M_H_START); }
static int alive(void)                    // half seconds
{
	int n = 0;

	while (n < 17 && is(M_H_ALIVE + n))
		n++;
	return n;
}

static void say(int t, char *b)
{
	char *o = b;

	*b = 0;
	if (t == 0) {
		if (latch_held())
			Put(b, "POWER STAYED ON");
		else if (latch_cut() >= 0)
			Put(PutInt(Put(o, "WENT OFF IN "), MS[latch_cut()]), " MS");
		else
			Put(b, "NOT DONE");
	} else if (t == 1)
		Put(b, !is(M_S_START) ? "NOT DONE" : is(M_S_2000) ? "SWITCH CUTS NOTHING" : is(M_S_NOBODY) ? "NOBODY SWITCHED OFF"
		       : is(M_S_SEEN) ? "SWITCH SEEN,THEN OFF" : "OFF BY SWITCH");
	else if (!is(M_H_START))
		Put(b, "NOT DONE");
	else {
		o = PutInt(Put(b, is(M_H_END) ? "HUNG " : "STOPPED AT "), alive() / 2);
		Put(o, alive() & 1 ? ".5 S" : ".0 S");
	}
}

// ------------------------------------------------------------------ the tests: they block, the latch is high again at the end
static void test_latch(void)
{
	for (int i = 0; i < 5; i++) {
		if (is(M_L_OK + i))
			continue;
		mark(M_L_START + i);
		if (s_fail)
			return;
		latch(false);
		SYSTEM_DelayMs(MS[i]);
		latch(true);
		mark(M_L_OK + i);
		SYSTEM_DelayMs(300);
	}
}

static void test_switch(void)
{
	uint32_t t0, off = 0;

	mark(M_S_START);
	if (s_fail)
		return;
	t0 = SYSTEM_Ms();
	latch(false);
	while (SYSTEM_Ms() - t0 < 15000u) {
		SYSTEM_DelayMs(2);
		if (!switch_off()) {
			off = 0;
			continue;
		}
		if (!off) {
			off = SYSTEM_Ms() | 1u;
			mark(M_S_SEEN);
		}
		if (SYSTEM_Ms() - off >= 100u && !is(M_S_100))
			mark(M_S_100);
		if (SYSTEM_Ms() - off >= 500u && !is(M_S_500))
			mark(M_S_500);
		if (SYSTEM_Ms() - off >= 2000u) {
			mark(M_S_2000);
			break;
		}
	}
	latch(true);                          // a switch that is off now: the system's own power-off follows
	if (!is(M_S_2000))
		mark(M_S_NOBODY);
}

static void test_hang(void)
{
	uint32_t t0;

	mark(M_H_START);
	if (s_fail)
		return;
	SYSTEM_WatchdogClear();
	t0 = SYSTEM_Ms();
	latch(false);
	for (int n = 0; n < 17;) {            // nothing here clears the watchdog
		if (SYSTEM_Ms() - t0 >= 500u * (uint32_t)(n + 1))
			mark(M_H_ALIVE + n++);
	}
	SYSTEM_WatchdogClear();
	latch(true);
	mark(M_H_END);
}

// the system's own power-off (PB11 high for 0.2 s) does not run while this does
static void test_stay(void)
{
	uint32_t t0 = SYSTEM_Ms(), off = 0, last = 99;
	int n = 0;

	for (;;) {
		SYSTEM_DelayMs(20);
		if (!off) {
			if (SYSTEM_Ms() - t0 >= 15000u)
				return;                   // nobody switched off
			if (!switch_off())
				continue;
			mark(M_K_OFF);
			off = SYSTEM_Ms();
			Clear("POWER TEST", "");
			PrintBig(24, "SWITCH OFF", COLOR_TX);
			PrintBig(46, "STILL ON", COLOR_RX);
			Print(8, "SWITCH ON: GO ON", COLOR_TEXT);
		}
		uint32_t s = (SYSTEM_Ms() - off) / 1000u;
		if (s != last) {
			char b[12];
			last = s;
			Put(PutInt(b, (int)s), " S   ");
			PrintBig(70, b, COLOR_TEXT);
		}
		while (n < 12 && s >= 5u * (uint32_t)(n + 1))
			mark(M_K_ALIVE + n++);
		if (s >= 60u)
			return;                       // the system switches the radio off now
		if (!switch_off()) {
			SYSTEM_DelayMs(50);           // not a bounce
			if (!switch_off()) {
				mark(M_K_BACK);
				return;
			}
		}
	}
}

// ------------------------------------------------------------------ the pages
static void list(void)
{
	char b[24];
	static const char *const N[3] = { "1 LATCH", "2 SWITCH", "3 HANG" };

	Clear("POWER TEST", CRASH_Restarted() ? "RESTARTED" : "");
	if (!s_mine) {
		Print(1, gAppsFlashOk ? "ITS PLACE IS NOT EMPTY" : "NO FLASH", COLOR_TX);
		return;
	}
	for (int t = 0; t < 3; t++) {
		Print(2 * t, is(M_SELF + t) ? t == 0 ? "1 LATCH  CAME BACK" : t == 1 ? "2 SWITCH CAME BACK" : "3 HANG   CAME BACK" : N[t], COLOR_ACCENT);
		say(t, b);
		Print(2 * t + 1, b, done(t) || ended(t) ? COLOR_TEXT : COLOR_DIM);
	}
	Print(6, "4 RUNDOWN", COLOR_ACCENT);
	if (s_low)
		Put(PutInt(Put(PutInt(Put(b, "LOW "), s_low), " MV  "), s_tens * 10), " MIN");
	else
		Put(b, "NOT DONE");
	Print(7, b, s_low ? COLOR_TEXT : COLOR_DIM);
	if (!is(M_K_OFF))
		Put(b, "5 STAY ON");
	else {
		int n = 0;
		while (n < 12 && is(M_K_ALIVE + n))
			n++;
		Put(PutInt(Put(b, "5 STAY ON "), n * 5), is(M_K_BACK) ? " S+ BACK" : " S+");
	}
	Print(8, s_fail ? "FLASH WRITE FAILED" : b, s_fail ? COLOR_TX : COLOR_ACCENT);
	Print(9, "1-5 START  0 WIPE", COLOR_DIM);
}

static void ask(void)
{
	static const char *const L[4][4] = {
		{ "LATCH OFF, 5 STEPS", "SWITCH STAYS ON.", "THE RADIO MAY GO OFF", "OR RESTART." },
		{ "LATCH OFF 15 S.", "TURN THE SWITCH OFF", "WHILE IT SAYS SO.", "" },
		{ "LATCH OFF AND HANG.", "HANDS OFF FOR 10 S.", "IT MAY RESTART.", "" },
		{ "LATCH STAYS ON.", "SWITCH OFF WHEN IT", "SAYS SO, THEN ON", "AGAIN IN 60 S." },
	};
	const char *const *l = L[s_test == 4 ? 3 : s_test];

	Clear("POWER TEST", "");
	for (int i = 0; i < 4; i++)
		Print(i, l[i], COLOR_TEXT);
	Print(5, "CHARGER AND CABLE OUT", COLOR_WARN);
	Print(6, "OPEN CASE OR BATTERY", COLOR_WARN);
	Print(7, "IN REACH", COLOR_WARN);
	Print(9, "MENU START  EXIT BACK", COLOR_DIM);
}

static void rundown(void)
{
	char b[24];
	uint16_t v = BATTERY_Millivolts();

	Put(PutInt(Put(b, "NOW  "), v), " MV");
	Print(1, b, v < 6100 ? COLOR_TX : COLOR_TEXT);
	Put(PutInt(Put(b, "LOW  "), s_low), " MV");
	Print(2, b, COLOR_TEXT);
	Put(PutInt(Put(b, "TIME "), s_tens * 10), " MIN");
	Print(3, b, COLOR_TEXT);
	Print(5, v && v < 6100 ? "UNDER 6.1V HURTS CELLS" : "", COLOR_TX);
	Print(6, "IT LOGS WHILE OPEN,", COLOR_DIM);
	Print(7, "ASLEEP TOO.", COLOR_DIM);
	Print(9, "EXIT STOP", COLOR_DIM);
}

static void start(int t)
{
	s_test = (uint8_t)t;
	s_redraw = true;
	if (t == 3) {
		s_page = P_RUN;
		s_part = gAppsUptimeMs;
		s_next = 0;
	} else if (t == 4)
		s_page = P_ASK;
	else if (t && !latch_held()) {      // where the latch cuts the power, 2 and 3 can only show the same
		Print(8, latch_cut() >= 0 ? "NOT NEEDED: 1 CUTS IT" : "DO 1 FIRST", COLOR_WARN);
		s_redraw = false;
	} else if (done(t) || ended(t)) {
		Print(8, "DONE. 0 WIPES IT", COLOR_WARN);
		s_redraw = false;
	} else
		s_page = P_ASK;
}

static void next_question(void)
{
	s_page = P_LIST;
	for (int t = 0; t < 3; t++)
		if (s_mine && ended(t) && !is(M_SELF + t) && !is(M_NOT + t)) {
			s_test = (uint8_t)t;
			s_page = P_BACK;
			break;
		}
	s_redraw = true;
}

static void enter(void)
{
	s_fail = false;
	load();
	next_question();
}

static void leave(void) { latch(true); }

static void wipe(void)
{
	static const uint8_t FF[32] = {
		255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
		255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255 };

	s_fail = STORE_Put(REC + 64u, FF) || STORE_Put(REC + 32u, FF) || STORE_Put(REC, FF);
	load();
}

static AppsResult_t key(KEY_Code_t k)
{
	int d = KEY_Digit(k);

	if (s_page == P_COUNT)                // any key stops it
		s_page = P_LIST;
	else if (s_page == P_LIST) {
		if (k == KEY_ACT_EXIT)
			return APPS_EXIT;
		if (!s_mine)
			return APPS_STAY;
		if (d >= 1 && d <= 5) {
			start(d - 1);
			return APPS_STAY;
		}
		if (d == 0)
			s_page = P_WIPE;
	} else if (s_page == P_BACK) {
		if (d == 1 || d == 2) {
			mark((d == 1 ? M_SELF : M_NOT) + s_test);
			next_question();
		} else if (k == KEY_ACT_EXIT)
			s_page = P_LIST;
	} else if (s_page == P_WIPE) {
		if (d == 0) {
			if (BATTERY_Millivolts() >= 7000)
				wipe();
			else {
				Print(8, "BATTERY UNDER 7.0 V", COLOR_TX);
				return APPS_STAY;
			}
		}
		s_page = P_LIST;
	} else if (s_page == P_ASK && k == KEY_ACT_MENU) {
		s_page = P_COUNT;
		s_at = gAppsUptimeMs + 3000;
	} else if (k == KEY_ACT_EXIT)
		s_page = P_LIST;
	else
		return APPS_STAY;
	s_redraw = true;
	return APPS_STAY;
}

static AppsResult_t tick(bool full)
{
	char b[24];

	if (s_page == P_COUNT && (int32_t)(gAppsUptimeMs - s_at) >= 0) {
		s_page = P_LIST;
		Clear("POWER TEST", "");
		PrintBig(40, s_test == 1 || s_test == 4 ? "SWITCH" : "WAIT", COLOR_TX);
		if (s_test == 1 || s_test == 4)
			PrintBig(62, "OFF NOW", COLOR_TX);
		if (s_test == 0)
			test_latch();
		else if (s_test == 1)
			test_switch();
		else if (s_test == 4)
			test_stay();
		else
			test_hang();
		s_redraw = true;
	}
	if (s_page == P_RUN) {
		uint32_t gone = gAppsUptimeMs - s_part;
		if (gone >= 600000u) {
			s_part += 600000u;
			if (s_tens < 256)
				clear_bit(TIME, s_tens++);
		}
		if (gAppsUptimeMs >= s_next) {
			uint16_t v = BATTERY_Millivolts();
			s_next = gAppsUptimeMs + 1000;
			if (v >= 4000 && v < 9120 && (!s_low || v + 20 <= s_low)) {
				clear_bit(VOLTS, (v - 4000) / 20);
				s_low = (uint16_t)(v / 20 * 20);
			}
			if (!full && !s_redraw)
				rundown();
		}
	}
	if (!full && !s_redraw)
		return APPS_STAY;
	s_redraw = false;
	if (s_page == P_LIST)
		list();
	else if (s_page == P_ASK)
		ask();
	else if (s_page == P_RUN) {
		Clear("RUNDOWN", "");
		rundown();
	} else {
		Clear("POWER TEST", "");
		if (s_page == P_COUNT) {
			PrintBig(40, "IN 3 S", COLOR_WARN);
			Print(9, "ANY KEY STOPS IT", COLOR_DIM);
		} else if (s_page == P_WIPE) {
			Print(1, "FORGET ALL RESULTS?", COLOR_TEXT);
			Print(9, "0 YES  EXIT NO", COLOR_DIM);
		} else {
			say(s_test, b);
			Print(1, s_test == 0 ? "TEST 1 ENDED IT:" : s_test == 1 ? "TEST 2 ENDED IT:" : "TEST 3 ENDED IT:", COLOR_TEXT);
			Print(2, b, COLOR_ACCENT);
			Print(4, "DID THE RADIO COME", COLOR_TEXT);
			Print(5, "BACK BY ITSELF?", COLOR_TEXT);
			Print(7, "1 YES   2 NO", COLOR_DIM);
		}
	}
	return APPS_STAY;
}

USER_APP("POWER TEST", enter, key, tick, leave, "1 LATCH  2 SWITCH\n3 HANG   4 RUNDOWN\n5 STAY ON\n0      WIPE RESULTS\nCHARGER, CABLE OUT\nEXIT   LEAVE");
