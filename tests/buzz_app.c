// BUZZ TEST: can decoded digital voice (the processor's DAC) be heard over the raw digital signal (the radio chip's own audio)?
// Both reach the speaker before the volume knob (FM RADIO, on the DAC, gets quieter with it), so the knob can't part them; the chip's
// own output level can. This app holds the squelch open on the selected side's frequency with the receive filters off (as the wire's
// decoders have them), so the hiss stands for the digital signal, and steps the chip's level down (REG_48: gain bits 4-9, DAC gain
// bits 0-3; 0xB3BF at start). The wire's signal (docs/RX-WIRE.md) drops with it: the screen shows how big it still is.
//   UP / DOWN   the chip's level, step 0 (as always) to 11 (none)       MENU  a 1 kHz beep on the DAC, as the voice would come
//   EXIT        everything put back
// The cable must be out: a plug in the jack turns the speaker off. Needs a system with WIRE_Start. Receive only. Not part of the firmware.
#define APP_VERSION "1.0"
#include "app/userapp.h"
#include "driver/bk4819.h"

static const uint8_t G2[12] = { 59, 59, 59, 59, 59, 59, 59, 59, 40, 25, 12, 0 };
static const uint8_t DG[12] = { 15, 12, 9, 6, 4, 2, 1, 0, 0, 0, 0, 0 };
static uint16_t s_keep2b, s_keep48;
static uint8_t  s_step, s_row;
static uint32_t s_next;
static bool     s_wire;
static volatile int16_t s_lo = 32767, s_hi = -32768;
static int      s_pp, s_mid;

static void tap(const int16_t *x, uint32_t n)           // in the wire's interrupt
{
	for (uint32_t i = 0; i < n; i++) {
		if (x[i] < s_lo)
			s_lo = x[i];
		if (x[i] > s_hi)
			s_hi = x[i];
	}
}

static void level(void)
{
	BK4819_WriteRegister(0x48, (uint16_t)(0xB000u | (uint16_t)G2[s_step] << 4 | DG[s_step]));
}

static void enter(void)
{
	APP_HoldSaves(true);
	APP_OwnSide();
	RADIO_ProbeBegin();
	s_keep2b = BK4819_ReadRegister(0x2B);
	s_keep48 = BK4819_ReadRegister(0x48);
	RADIO_ProbeListen(gVfo.freq);
	BK4819_WriteRegister(0x2B, (uint16_t)(s_keep2b | 0x0700u));
	s_step = 0;
	level();
	s_wire = WIRE_Start(tap);
}

static void leave(void)
{
	WIRE_Stop();
	BK4819_WriteRegister(0x48, s_keep48);
	BK4819_WriteRegister(0x2B, s_keep2b);
	RADIO_ProbeEnd();
	APP_HoldSaves(false);
}

static AppsResult_t key(KEY_Code_t k)
{
	if (k == KEY_ACT_EXIT)
		return APPS_EXIT;
	if (k == KEY_ACT_UP && s_step > 0u)
		s_step--;
	else if (k == KEY_ACT_DOWN && s_step < 11u)
		s_step++;
	else if (k == KEY_ACT_MENU)
		RADIO_Beep(1000, 700);
	level();
	s_row = 0;
	return APPS_STAY;
}

static AppsResult_t tick(bool full)
{
	char b[30], *o = b;

	if (full) {
		Clear("BUZZ TEST", "RX ONLY");
		s_row = 0;
	}
	if (s_row >= 6u) {
		if (gAppsUptimeMs < s_next)
			return APPS_STAY;
		s_next = gAppsUptimeMs + 500u;
		s_pp = s_hi > s_lo ? (s_hi - s_lo) / 16 : 0;    // counts of the 10-bit converter
		s_mid = s_hi > s_lo ? (s_hi + s_lo) / 32 + 512 : 0;
		s_lo = 32767;
		s_hi = -32768;
		s_row = 0;
	}
	b[0] = 0;
	switch (s_row) {
	case 0: o = PutInt(Put(b, "STEP "), s_step); Put(o, s_step ? " (LOWER)" : " (AS ALWAYS)"); break;
	case 1: o = PutInt(Put(b, "GAIN "), G2[s_step]); PutInt(Put(o, " DAC "), DG[s_step]); break;
	case 2: if (s_wire) PutInt(Put(b, "WIRE SWING "), s_pp); else Put(b, "NO WIRE SAMPLER"); break;
	case 3: if (s_wire) PutInt(Put(b, "WIRE MIDDLE "), s_mid); break;
	case 4: Put(b, "MENU: BEEP ON THE DAC"); break;
	case 5: Put(b, "UP DOWN: CHIP LEVEL"); break;
	}
	Print(s_row * 2, b, s_row < 4u ? COLOR_TEXT : COLOR_DIM);
	s_row++;
	return APPS_STAY;
}

USER_APP_RX("BUZZ TEST", enter, key, tick, leave, "UP DOWN CHIP LEVEL\nMENU  DAC BEEP\nEXIT  ALL BACK\nCABLE OUT TO HEAR");
