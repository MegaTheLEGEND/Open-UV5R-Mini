// RX PATH: which way into the receiver is the least deaf at a frequency the radio is not made for. Receive only.
// A signal that is always there (a control channel, a beacon) is typed; each way is measured on it and 100 kHz beside it, over and
// over, and the ways are listed by the difference. Not part of the firmware; made on the page (docs/MAKE-APPS.md).
#define APP_VERSION "1.1"
#include "app/userapp.h"
#include "board.h"
#include "driver/bk4819.h"
#include "driver/gpio.h"

#ifndef START_AT
#define START_AT 0u              // 10 Hz
#endif
// tuned to f, or to a third or a half of it (the mixer also hears its oscillator's harmonics)
static const struct { uint8_t div; char name[4]; } TUNE[] = { { 1, "F" }, { 3, "F/3" }, { 2, "F/2" } };
#define TUNES   3u
// PC7 low is the UHF front end, GPIO5 clear the VHF one (docs/RE-NOTES.md); the transmitter's GPIOs are not touched
static const char PATH[4][5] = { "BOTH", "VHF", "UHF", "NONE" };   // bit 0 PC7, bit 1 GPIO5: 00 both on, 01 VHF, 10 UHF, 11 none
#define GAINS   2u                                    // the chip's own gain control; its highest gain, fixed
#define WAYS    (TUNES * 4u * GAINS)
#define SETTLE  20u                                   // ms, of the timer: SYSTEM_DelayUs is several times too short at 120 MHz
#define BESIDE  10000                                 // 10 Hz

static uint32_t s_f, s_next;
static int32_t  s_on[WAYS], s_off[WAYS];              // sums of RSSI
static uint16_t s_n[WAYS], s_r13, s_r33, s_r7e;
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
	s_r13 = BK4819_ReadRegister(0x13);
	s_r33 = BK4819_ReadRegister(0x33);
	s_r7e = BK4819_ReadRegister(0x7E);
	s_pc7 = (GPIO_PIN_TO_PORT(PIN_RX_FRONT)->OUT & GPIO_PIN_TO_BIT(PIN_RX_FRONT)) != 0;
	RADIO_ProbeBegin();
	RADIO_ProbeListen(85100000u);                     // the wide filter
	RADIO_ProbeListen(0);
	s_f = START_AT;
	restart();
}

static void leave(void)
{
	BK4819_WriteRegister(0x7E, s_r7e);
	BK4819_WriteRegister(0x13, s_r13);
	BK4819_WriteRegister(0x33, s_r33);
	GPIO_Write(PIN_RX_FRONT, s_pc7);
	RADIO_ProbeEnd();                                 // tunes back, with the front end for it
	APP_HoldSaves(false);
}

// beside the signal: below (0, 1), on it (2), above it (3)
static uint16_t level(uint8_t way, uint8_t at)
{
	uint32_t f = s_f;
	uint16_t r33, a, b;
	uint8_t path = way / GAINS % 4u;

	if (at != 2)
		f = at < 2 ? f - BESIDE : f + BESIDE;
	f /= TUNE[way / GAINS / 4u].div;
	(void)RADIO_ProbeRssi(f, 0);
	GPIO_Write(PIN_RX_FRONT, path & 1u);
	r33 = (uint16_t)(BK4819_ReadRegister(0x33) & ~(0x20u << 8) & ~0x20u);
	BK4819_WriteRegister(0x33, (uint16_t)(path & 2u ? r33 | 0x20u : r33));
	if (way % GAINS) {
		BK4819_WriteRegister(0x13, 0x03FF);
		BK4819_WriteRegister(0x7E, (uint16_t)((s_r7e & 0x0FFFu) | 0x8000u | 3u << 12));
	} else {
		BK4819_WriteRegister(0x13, s_r13);
		BK4819_WriteRegister(0x7E, s_r7e);
	}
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
		Put(o, "TUNE PATH G DBM   DB");
	else {
		uint8_t w = s_order[s_top + r - 2u];
		int d = diff(w);
		if (s_f && d != -999) {
			for (int i = 0; i < 21; i++)
				b[i] = ' ';
			Put(b, TUNE[w / GAINS / 4u].name)[0] = ' ';
			Put(b + 4, PATH[w / GAINS % 4u])[0] = ' ';
			b[9] = w % GAINS ? 'M' : 'A';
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
		Clear("RX PATH", "RX ONLY");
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

USER_APP_RX("RX PATH", enter, key, tick, leave, "0-9   FREQUENCY, MENU\nMENU  START AGAIN\nUP/DN MORE WAYS\nDB: ABOVE THE NOISE\nF/3: TUNED TO A THIRD\nEXIT  LEAVE");
