// FLAT AUDIO: the receiver's audio with its filters switched off one by one, to hear whether the BK4819 can give the flat, raw
// signal a data decoder needs (a wire from its audio to the processor's PC6 would carry it; docs/RE-NOTES.md). Receive only: the
// selected side's frequency, the squelch held open, so the noise alone shows the difference. The cable must be out: a plug in the
// jack turns the speaker off.
//   1  the 300 Hz high-pass off / on      (REG_2B bit 10)
//   2  the 3 kHz low-pass off / on        (REG_2B bit 9)
//   3  de-emphasis off / on               (REG_2B bit 8)
//   4  the audio's kind: FM, BASEBAND 1, BASEBAND 2, FSK OUT (REG_47 bits 8-11: 1, 4, 5, 8)
//   0  everything as normal
// From the PC (radiomon, over the cable or Bluetooth): `!app f F` listens on F (10 Hz units, as gVfo.freq) with the same settings,
// `!app s` says the frequency and the settings. Still receive only.
// The register meanings are the UV-K5 community's, for the BK4819; this radio's chip is a copy, so they may not hold. All is put back
// when the app closes. Not part of the firmware. Measured on one NRF radio (docs/RE-NOTES.md): the bits hold.
#define APP_VERSION "1.1"
#include "app/userapp.h"
#include "driver/bk4819.h"
#include "app/monitor.h"

static const uint8_t KIND[] = { 1, 4, 5, 8 };
static const char *const KIND_NAME[] = { "FM", "BASEBAND 1", "BASEBAND 2", "FSK OUT" };
static uint16_t s_keep2b, s_keep47, s_bits;
static uint8_t  s_kind, s_row;
static uint32_t s_next, s_freq;

static const char *num(const char *s, uint32_t *v)
{
	while (*s == ' ')
		s++;
	for (*v = 0; *s >= '0' && *s <= '9'; s++)
		*v = *v * 10u + (uint32_t)(*s - '0');
	return s;
}

static void apply(void)
{
	BK4819_WriteRegister(0x2B, (uint16_t)((s_keep2b & ~0x0700u) | s_bits));
	BK4819_WriteRegister(0x47, (uint16_t)((s_keep47 & ~0x0F00u) | (uint16_t)KIND[s_kind] << 8));
	s_row = 0;
}

static bool command(const char *s)
{
	char b[60];
	uint32_t f;

	if (*s == 'f') {
		num(s + 1, &f);
		if (f < 1800000u || f > 130000000u)
			return false;
		s_freq = f;
		RADIO_ProbeListen(f);
		apply();
	} else if (*s != 's')
		return false;
	char *o = PutInt(Put(b, "@flat f "), (int)s_freq);
	o = PutInt(Put(o, " 2b "), BK4819_ReadRegister(0x2B));
	PutInt(Put(o, " 47 "), BK4819_ReadRegister(0x47));
	MON_Line(b);
	return true;
}

static void enter(void)
{
	APP_HoldSaves(true);
	APP_OwnSide();
	RADIO_ProbeBegin();
	s_freq = gVfo.freq;
	RADIO_ProbeListen(s_freq);                            // the squelch held open: noise is heard
	s_keep2b = BK4819_ReadRegister(0x2B);
	s_keep47 = BK4819_ReadRegister(0x47);
	s_bits = 0;
	s_kind = 0;
	apply();
	gMonApp = command;
}

static void leave(void)
{
	gMonApp = 0;
	BK4819_WriteRegister(0x2B, s_keep2b);
	BK4819_WriteRegister(0x47, s_keep47);
	RADIO_ProbeEnd();                                     // the receiver as the radio had it
	APP_HoldSaves(false);
}

static AppsResult_t key(KEY_Code_t k)
{
	if (k == KEY_ACT_EXIT)
		return APPS_EXIT;
	if (k == KEY_1) s_bits ^= 1u << 10;
	else if (k == KEY_2) s_bits ^= 1u << 9;
	else if (k == KEY_3) s_bits ^= 1u << 8;
	else if (k == KEY_4) s_kind = (uint8_t)((s_kind + 1u) % sizeof KIND);
	else if (k == KEY_0) { s_bits = 0; s_kind = 0; }
	else
		return APPS_STAY;
	apply();
	return APPS_STAY;
}

static void row(uint8_t r)
{
	char b[40];

	b[0] = 0;
	switch (r) {
	case 0: Put(Put(b, "1 HIGH-PASS "), s_bits & 1u << 10 ? "OFF" : "ON"); break;
	case 1: Put(Put(b, "2 LOW-PASS  "), s_bits & 1u << 9 ? "OFF" : "ON"); break;
	case 2: Put(Put(b, "3 DE-EMPH   "), s_bits & 1u << 8 ? "OFF" : "ON"); break;
	case 3: Put(Put(b, "4 "), KIND_NAME[s_kind]); break;
	case 4: PutInt(Put(b, "KHZ "), (int)(s_freq / 100u)); break;
	case 6: Put(b, "0 ALL NORMAL"); break;
	case 7: Put(b, "CABLE OUT TO HEAR"); break;
	case 9: Put(b, "EXIT LEAVES"); break;
	}
	Print(r, b, r < 4u ? COLOR_TEXT : COLOR_DIM);
}

static AppsResult_t tick(bool full)
{
	if (full) {
		Clear("FLAT AUDIO", "RX ONLY");
		s_row = 0;
		s_next = 0;
	}
	if (s_row < 10)
		row(s_row++);
	else if (gAppsUptimeMs >= s_next) {
		s_next = gAppsUptimeMs + 500u;
		s_row = 0;
	}
	return APPS_STAY;
}

USER_APP_RX("FLAT AUDIO", enter, key, tick, leave, "1 2 3  FILTERS\n4  AUDIO KIND\n0  ALL NORMAL\nEXIT  LEAVE");
