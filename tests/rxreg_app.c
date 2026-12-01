// RX REG: tuned straight to a frequency the radio is not made for, which of the receiver chip's settings hears the most. Receive only.
// As RX PATH (rxpath_app.c): a signal that is always there is typed, each setting is measured on it and 100 kHz beside it. The settings
// are tried one at a time, with the UHF and with the VHF front end, and all are put back on EXIT. Not part of the firmware.
#define APP_VERSION "1.1"
#include "app/userapp.h"
#include "board.h"
#include "driver/bk4819.h"
#include "driver/gpio.h"

#ifndef START_AT
#define START_AT 0u              // 10 Hz
#endif
// one register changed, 0: none; dev: tuned off by this, 10 Hz. What the registers do is only known in part (the UV-K5 firmwares' notes)
static const struct { char name[7]; uint8_t reg; uint16_t v; int16_t dev; } SET[] = {
	{ "BASE", 0, 0, 0 },          { "NARROW", 0x43, 0x4048, 0 }, { "+5K", 0, 0, 500 },          { "-5K", 0, 0, -500 },
	{ "37 9D", 0x37, 0x9D1F, 0 }, { "37 1F", 0x37, 0x1F0F, 0 },  { "37 9F", 0x37, 0x9F1F, 0 },               // supplies
	{ "3E 50", 0x3E, 0x5000, 0 }, { "3E 80", 0x3E, 0x8000, 0 },  { "3E FF", 0x3E, 0xFFFF, 0 },               // where the VCO's band changes
	{ "1F 50", 0x1F, 0x5450, 0 }, { "1F 58", 0x1F, 0x5458, 0 },  { "1F 5F", 0x1F, 0x545F, 0 },               // the PLL's charge pump
	{ "IF 0", 0x3D, 0x0000, 0 },  { "IF 15", 0x3D, 0x1555, 0 },  { "AGC", 0x7E, 0, 0 },
};
static const uint8_t REGS[] = { 0x13, 0x1F, 0x33, 0x37, 0x3D, 0x3E, 0x43, 0x7E };     // put back
#define NREGS   (sizeof REGS)
static const char PATH[2][4] = { "UHF", "VHF" };      // PC7 low and GPIO5 set; PC7 high and GPIO5 clear. The transmitter's GPIOs stay off
#define WAYS    (2u * sizeof SET / sizeof SET[0])
#define SETTLE  20u                                   // ms, of the timer: SYSTEM_DelayUs is several times too short at 120 MHz
#define BESIDE  10000                                 // 10 Hz

static uint32_t s_f, s_next;
static int32_t  s_on[WAYS], s_off[WAYS];              // sums of RSSI
static uint16_t s_n[WAYS], s_reg[NREGS];
static uint8_t  s_way, s_at, s_row, s_top, s_digits, s_order[WAYS];
static char     s_typed[8];
static bool     s_pc7;

static void restart(void)
{
	memset(s_on, 0, sizeof s_on);
	memset(s_off, 0, sizeof s_off);
	memset(s_n, 0, sizeof s_n);
	s_way = s_at = s_row = s_top = 0;
	for (uint8_t i = 0; i < WAYS; i++)
		s_order[i] = i;
}

static void enter(void)
{
	APP_HoldSaves(true);
	APP_OwnSide();
	for (unsigned i = 0; i < NREGS; i++)
		s_reg[i] = BK4819_ReadRegister(REGS[i]);
	s_pc7 = (GPIO_PIN_TO_PORT(PIN_RX_FRONT)->OUT & GPIO_PIN_TO_BIT(PIN_RX_FRONT)) != 0;
	RADIO_ProbeBegin();
	RADIO_ProbeListen(85100000u);                     // the wide filter
	RADIO_ProbeListen(0);
	(void)RADIO_ProbeRssi(85100000u, 0);
	s_f = START_AT;
	restart();
}

static void leave(void)
{
	for (unsigned i = 0; i < NREGS; i++)
		BK4819_WriteRegister(REGS[i], s_reg[i]);
	GPIO_Write(PIN_RX_FRONT, s_pc7);
	RADIO_ProbeEnd();                                 // tunes back, with the front end for it
	APP_HoldSaves(false);
}

// beside the signal: below (0, 1), on it (2), above it (3)
static uint16_t level(uint8_t way, uint8_t at)
{
	uint32_t f = s_f;
	uint16_t a, b, r33;
	uint8_t w = way / 2u;
	bool vhf = way & 1u;

	if (at != 2)
		f = at < 2 ? f - BESIDE : f + BESIDE;
	f = (uint32_t)((int32_t)f + SET[w].dev);
	for (unsigned i = 0; i < NREGS; i++)
		if (REGS[i] != 0x33 && REGS[i] != 0x43)
			BK4819_WriteRegister(REGS[i], s_reg[i]);
	BK4819_WriteRegister(0x43, 0x3028);               // the wide filter
	BK4819_WriteRegister(0x13, 0x03FF);               // the highest gain, fixed
	BK4819_WriteRegister(0x7E, (uint16_t)((s_reg[NREGS - 1u] & 0x0FFFu) | 0x8000u | 3u << 12));
	if (SET[w].reg == 0x7E) {
		BK4819_WriteRegister(0x13, s_reg[0]);
		BK4819_WriteRegister(0x7E, s_reg[NREGS - 1u]);
	} else if (SET[w].reg)
		BK4819_WriteRegister(SET[w].reg, SET[w].v);
	GPIO_Write(PIN_RX_FRONT, vhf);
	r33 = (uint16_t)(BK4819_ReadRegister(0x33) & ~(0x20u << 8) & ~0x20u);
	BK4819_WriteRegister(0x33, (uint16_t)(vhf ? r33 : r33 | 0x20u));
	BK4819_WriteRegister(0x38, (uint16_t)f);
	BK4819_WriteRegister(0x39, (uint16_t)(f >> 16));
	BK4819_WriteRegister(0x30, 0x0000);               // the VCO again, with the setting
	BK4819_WriteRegister(0x30, 0xBFF1);
	SYSTEM_DelayMs(SETTLE);
	a = BK4819_GetRSSI();
	SYSTEM_DelayMs(2);
	b = BK4819_GetRSSI();
	return (uint16_t)(a + b);                         // quarters of a dB
}

// difference, in tenths of a dB; -999: not measured yet
static int diff(uint8_t w) { return s_n[w] ? (int)((s_on[w] - s_off[w] / 2) * 10 / (4 * s_n[w])) : -999; }

static AppsResult_t key(KEY_Code_t k)
{
	int d = KEY_Digit(k);

	s_next = 0;
	if (d >= 0) {
		if (s_digits < 7) {
			s_typed[s_digits++] = (char)('0' + d);
			s_typed[s_digits] = 0;
		}
	} else if (k == KEY_ACT_EXIT) {
		if (!s_digits)
			return APPS_EXIT;
		s_digits = 0;
	} else if (k == KEY_ACT_MENU) {
		if (s_digits) {
			uint32_t f = 0;
			for (int i = 0; i < 8; i++)
				f = f * 10u + (i < s_digits ? (uint32_t)(s_typed[i] - '0') : 0u);
			s_digits = 0;
			if (!FREQ_OK(f)) {
				RADIO_Beep(400, 100);
				return APPS_STAY;
			}
			s_f = f;
		}
		restart();
	} else if (k == KEY_ACT_DOWN && s_top + 8u < WAYS)
		s_top++;
	else if (k == KEY_ACT_UP && s_top)
		s_top--;
	return APPS_STAY;
}

static char *tenths(char *o, int v)
{
	*o++ = v < 0 ? '-' : '+';
	if (v < 0)
		v = -v;
	o = PutInt(o, v / 10);
	*o++ = '.';
	*o++ = (char)('0' + v % 10);
	*o = 0;
	return o;
}

static void row(uint8_t r)
{
	char b[40], *o = b;
	uint16_t color = COLOR_DIM;

	b[0] = 0;
	if (r == 0) {
		color = COLOR_ACCENT;
		if (s_digits) {
			for (int i = 0; i < s_digits; i++) {
				if (i == 3)
					*o++ = '.';
				*o++ = s_typed[i];
			}
			Put(o, "_  MENU");
		} else if (s_f) {
			o = PutInt(o, (int)(s_f / 100000u));
			*o++ = '.';
			for (uint32_t k = 1000, f = s_f % 100000u / 10u; k; k /= 10)
				*o++ = (char)('0' + f / k % 10u);
			PutInt(Put(o, "  ROUND "), s_n[WAYS - 1u]);
		} else
			Put(o, "TYPE A FREQUENCY");
	} else if (r == 1)
		Put(o, "SET    PATH DBM   DB");
	else {
		uint8_t w = s_order[s_top + r - 2u];
		int d = diff(w);
		if (s_f && d != -999) {
			for (int i = 0; i < 21; i++)
				b[i] = ' ';
			Put(b, SET[w / 2u].name)[0] = ' ';
			Put(b + 7, PATH[w & 1u])[0] = ' ';
			o = PutInt(b + 11, (int)(s_on[w] / (4 * s_n[w])) - 160);
			*o = ' ';
			tenths(b + 16, d);
			color = d >= 60 ? COLOR_RX : d >= 20 ? COLOR_WARN : COLOR_DIM;
		}
	}
	Print(r, b, color);
}

static void sort(void)
{
	for (unsigned i = 1; i < WAYS; i++)
		for (unsigned j = i; j && diff(s_order[j]) > diff(s_order[j - 1u]); j--) {
			uint8_t t = s_order[j];
			s_order[j] = s_order[j - 1u];
			s_order[j - 1u] = t;
		}
}

static AppsResult_t tick(bool full)
{
	static uint16_t on, off;

	if (full) {
		Clear("RX REG", "RX ONLY");
		s_next = 0;
	}
	if (s_f) {
		uint16_t l = level(s_way, s_at);
		// the first is thrown away: after another way the gain control takes longer than one reading to settle
		if (s_at == 0)
			off = 0;
		else if (s_at == 2)
			on = l;
		else
			off = (uint16_t)(off + l);
		if (++s_at == 4u) {
			s_at = 0;
			s_on[s_way] += on;
			s_off[s_way] += off;
			s_n[s_way]++;
			if (++s_way == WAYS) {
				s_way = 0;
				if (s_n[0] >= 2000u)                  // days of it: the sums stay small
					restart();
			}
		}
	}
	if (s_row < 10)
		row(s_row++);
	else if (gAppsUptimeMs >= s_next) {
		s_next = gAppsUptimeMs + 1000;
		s_row = 0;
		sort();
	}
	return APPS_STAY;
}

USER_APP_RX("RX REG", enter, key, tick, leave, "0-9   FREQUENCY, MENU\nMENU  START AGAIN\nUP/DN MORE SETTINGS\nDB: ABOVE THE NOISE\nEXIT  LEAVE");
