// FSK LOOK: whether a data signal is on a frequency, how strong, and whether the BK4819's modem finds a given sync word in it
// (tests/fsklook.py drives it). It only counts sync words: the modem's data register is never read, so no message comes out.
// Receive only. Commands ("!app ..."), frequencies in 10 Hz:
//   i                                  what it is
//   l F COUNT MS                       the level, COUNT (up to 64) times, MS (up to 15) apart: raw RSSI, dBm = raw / 2 - 160
//   y F MODE BAUD SYNC INV MS          sync words (hex, 32 bits) seen in MS (up to 1000). MODE 0 plain FSK, 1 FFSK 1200/1800, 2 FFSK 1200/2400;
//                                      INV 1: the data turned round
// Not part of the firmware.
#define APP_VERSION "1.0"
#include "app/userapp.h"
#include "app/monitor.h"
#include "driver/bk4819.h"
#include "driver/system.h"

static const uint8_t REGS[] = { 0x70, 0x72, 0x58, 0x5A, 0x5B, 0x5C, 0x5D, 0x5E, 0x3F, 0x43 };
static uint16_t s_keep[sizeof REGS];
static uint32_t s_next, s_calls, s_hits;
static uint8_t  s_row;

static const char *num(const char *s, uint32_t *v)
{
	while (*s == ' ')
		s++;
	for (*v = 0; *s >= '0' && *s <= '9'; s++)
		*v = *v * 10u + (uint32_t)(*s - '0');
	return s;
}

static const char *hexnum(const char *s, uint32_t *v)
{
	while (*s == ' ')
		s++;
	*v = 0;
	for (;; s++) {
		uint32_t d = *s >= '0' && *s <= '9' ? (uint32_t)(*s - '0') : *s >= 'A' && *s <= 'F' ? (uint32_t)(*s - 'A' + 10) : 99u;
		if (d > 15u)
			return s;
		*v = *v << 4 | d;
	}
}

static void arm(uint16_t inv)
{
	BK4819_WriteRegister(0x59, (uint16_t)(0x4008u | inv));
	BK4819_WriteRegister(0x59, (uint16_t)(0x1008u | inv));
}

static bool command(const char *s)
{
	char b[120], *o;
	uint32_t f, n, ms, mode, baud, sync, inv, lo = 999, hi = 0, hits = 0, i;

	s_calls++;
	switch (*s++) {
	case 'i':
		MON_Line("@fsk 1");
		return true;
	case 'l':
		s = num(s, &f);
		s = num(s, &n);
		(void)num(s, &ms);
		if (!FREQ_OK(f) || n > 64u || ms > 15u)
			return false;
		(void)RADIO_ProbeRssi(f, 3200);
		BK4819_WriteRegister(0x43, 0x4048);               // narrow
		SYSTEM_DelayMs(20);
		o = Put(b, "@l");
		for (i = 0; i < n; i++) {
			SYSTEM_DelayMs(ms);
			*o++ = ' ';
			o = PutInt(o, (int)BK4819_GetRSSI());
			*o = 0;
			if ((i & 15u) == 15u || i + 1u == n) {
				MON_Line(b);
				o = Put(b, "@l");
			}
		}
		return true;
	case 'y':
		s = num(s, &f);
		s = num(s, &mode);
		s = num(s, &baud);
		s = hexnum(s, &sync);
		s = num(s, &inv);
		(void)num(s, &ms);
		if (!FREQ_OK(f) || mode > 2u || baud < 300u || baud > 4800u || ms > 1000u)
			return false;
		(void)RADIO_ProbeRssi(f, 3200);
		BK4819_WriteRegister(0x43, 0x4048);
		BK4819_WriteRegister(0x70, 0x00E0);
		BK4819_WriteRegister(0x72, (uint16_t)(baud * 1032444u / 100000u));
		BK4819_WriteRegister(0x58, mode == 0u ? 0x00C1 : mode == 1u ? 0x1FC3 : 0x13C7);
		BK4819_WriteRegister(0x5A, (uint16_t)(sync >> 16));
		BK4819_WriteRegister(0x5B, (uint16_t)sync);
		BK4819_WriteRegister(0x5C, 0x5625);
		BK4819_WriteRegister(0x5D, 63u << 8);
		BK4819_WriteRegister(0x5E, 64u << 3 | 4u);
		BK4819_WriteRegister(0x3F, (uint16_t)(BK4819_ReadRegister(0x3F) | BK4819_INT_FSK_SYNC));
		inv = inv ? 1u << 10 : 0;
		(void)BK4819_TakeFlags(BK4819_INT_FSK_RX);
		arm((uint16_t)inv);
		for (i = 0; i < ms; i += 5u) {
			SYSTEM_DelayMs(5);
			if (!(i % 50u)) {
				uint32_t r = BK4819_GetRSSI();
				if (r < lo) lo = r;
				if (r > hi) hi = r;
			}
			if (BK4819_TakeFlags(BK4819_INT_FSK_RX) & BK4819_INT_FSK_SYNC) {
				hits++;
				arm((uint16_t)inv);                           // what came after it is thrown away
			}
		}
		BK4819_WriteRegister(0x59, 0x4000);
		s_hits += hits;
		o = PutInt(Put(b, "@y "), (int)hits);
		o = PutInt(Put(o, " lo "), (int)lo);
		PutInt(Put(o, " hi "), (int)hi);
		MON_Line(b);
		return true;
	}
	return false;
}

static void enter(void)
{
	APP_HoldSaves(true);
	APP_OwnSide();
	RADIO_ProbeBegin();                                   // quiet
	for (unsigned i = 0; i < sizeof REGS; i++)
		s_keep[i] = BK4819_ReadRegister(REGS[i]);
	gMonApp = command;
}

static void leave(void)
{
	gMonApp = 0;
	BK4819_WriteRegister(0x59, 0x4000);
	for (unsigned i = 0; i < sizeof REGS; i++)
		BK4819_WriteRegister(REGS[i], s_keep[i]);
	(void)BK4819_TakeFlags(BK4819_INT_FSK_RX);
	RADIO_ProbeEnd();
	APP_HoldSaves(false);
}

static AppsResult_t key(KEY_Code_t k) { return k == KEY_ACT_EXIT ? APPS_EXIT : APPS_STAY; }

static void row(uint8_t r)
{
	char b[40];

	b[0] = 0;
	if (r == 0)
		Put(b, "THE PC DRIVES THIS");
	else if (r == 2)
		PutInt(Put(b, "COMMANDS "), (int)s_calls);
	else if (r == 3)
		PutInt(Put(b, "SYNC WORDS "), (int)s_hits);
	else if (r == 5)
		Put(b, "EXIT LEAVES");
	Print(r, b, r == 0 ? COLOR_ACCENT : COLOR_DIM);
}

static AppsResult_t tick(bool full)
{
	if (full) {
		Clear("FSK LOOK", "RX ONLY");
		s_next = 0;
		s_row = 0;
	}
	if (s_row < 10)
		row(s_row++);
	else if (gAppsUptimeMs >= s_next) {
		s_next = gAppsUptimeMs + 500u;
		s_row = 0;
	}
	return APPS_STAY;
}

USER_APP_RX("FSK LOOK", enter, key, tick, leave, "DRIVEN FROM THE PC\nCOUNTS SYNC WORDS\nEXIT  LEAVE");
