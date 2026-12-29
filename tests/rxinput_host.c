/* The wire check (src/app/rxinput.c) on the PC: the sampler and the radio chip are made up here. What counts: the wire is found by
 * the chip's 1000 Hz tone and nothing else, every chip register is put back, and it does not look while the receiver is not ours. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "app/rxinput.h"
#include "driver/bk4819.h"
#include "driver/io.h"
#include "driver/wire.h"
#include "radio/radio.h"
#include "ui/theme.h"

#include "bt/bt.h"
BtRaw_t gBtRaw;
bool AUDIO_On(void);
bool AUDIO_On(void) { return false; }
uint8_t gRxAudio, gWireFound;
uint16_t gTheme[THEME_COUNT];
static uint16_t reg[128];
static WireTap_t tapped;
static double level, hum, hum_hz, noise;   /* what PC6 has: the chip's tone, and other things */
static unsigned at, looks, applied;
static bool amp, amp_with_tone;
void IO_Amp(uint8_t who, bool on) { if (who == AUDIO_RX) amp = on; }
static RadioState_t state;
static bool probing, stuck, tx;
static char shown[2048];
uint16_t BK4819_ReadRegister(uint8_t r) { return reg[r]; }
void BK4819_WriteRegister(uint8_t r, uint16_t v) { reg[r] = v; if (r == 0x30 && v & 0x0008u) tx = true; }
RadioState_t RADIO_State(void) { return state; }
bool RADIO_Probing(void) { return probing; }
void RADIO_Apply(void) { applied++; reg[0x30] = 0xBFF1; }
void FMRX_BeepCancel(void) {}
bool WIRE_On(void) { return tapped != 0; }
bool WIRE_Start(WireTap_t t) { looks++; if (stuck) return false; tapped = t; return true; }
void WIRE_Stop(void) { tapped = 0; }
void SYSTEM_DelayMs(uint32_t ms)
{
	static unsigned rnd = 1;
	int16_t b[24];
	while (ms-- && tapped) {
		for (int i = 0; i < 24; i++, at++) {
			double v = -100, t = at / 24000.0;
			if (reg[0x70] >> 15 && reg[0x71] == 10324 && reg[0x30] == 0x0302)
				amp_with_tone |= amp, v += level * sin(2 * 3.14159265 * 1000 * t);
			v += hum * sin(2 * 3.14159265 * hum_hz * t);
			rnd = rnd * 1103515245u + 12345u;
			v += noise * ((rnd >> 16 & 1023) / 512.0 - 1);
			b[i] = (int16_t)(lrint(v) * 16);
		}
		tapped(b, 24);
	}
}
static bool feature_internal(void) { return gRxAudio == RX_AUDIO_INTERNAL || (gRxAudio == RX_AUDIO_AUTO && gWireFound == WIRE_NONE); }
const RxAudioFeature_t RX_AUDIO_FEATURE = { sizeof RX_AUDIO_FEATURE, RX_AUDIO_FEATURE_REV, 0, feature_internal, RXIN_Open };
uint8_t UI_PrintPadded(const char *s, uint8_t x, uint8_t y, uint16_t f, uint16_t b, uint8_t w)
{ (void)x; (void)y; (void)f; (void)b; (void)w; if (*s) { strcat(shown, s); strcat(shown, "|"); } return 0; }
static int fails;
static void ok(bool c, const char *what) { printf("%s %s\n", c ? "ok  " : "BAD ", what); fails += !c; }
static bool look(double l, double h, double hz, double n)
{
	level = l; hum = h; hum_hz = hz; noise = n; gWireFound = WIRE_NOT_LOOKED; reg[0x30] = 0xBFF1;
	return RXIN_Look();
}
int main(void)
{
	state = RADIO_RX;
	for (int i = 0; i < 128; i++)
		reg[i] = (uint16_t)(i * 257);
	ok(look(126, 0, 0, 0) && gWireFound == WIRE_THERE, "the tone at a wired radio's level: the wire is there");
	ok(reg[0x2B] == 0x2B2B && reg[0x47] == 0x4747 && reg[0x48] == 0x4848 && reg[0x71] == 0x7171 && !reg[0x70] && applied == 1 && !tx,
	   "the chip's registers are as before, the receiver set again, nothing transmitted");
	ok(look(0, 0, 0, 0) && gWireFound == WIRE_NONE, "silence: no wire");
	ok(look(0, 0, 0, 8) && gWireFound == WIRE_NONE, "noise only: no wire");
	ok(look(0, 60, 60, 2) && gWireFound == WIRE_NONE, "the mains' hum on an open pin: no wire");
	ok(look(4, 40, 60, 6) && gWireFound == WIRE_THERE, "a wire 30 times too weak, in hum and noise: still the wire");
	ok(look(0, 200, 50, 40) && gWireFound == WIRE_NONE, "a lot of hum and noise without a wire: none");
	state = RADIO_RX_OPEN; amp = true;
	ok(look(12.8, 0, 0, 0) && gWireFound == WIRE_THERE && !amp_with_tone, "with the squelch open too, and the speaker is off while the tone sounds");
	state = RADIO_TX; looks = 0;
	ok(!look(12.8, 0, 0, 0) && !looks && gWireFound == WIRE_NOT_LOOKED, "not while transmitting");
	state = RADIO_RX; probing = true;
	ok(!look(12.8, 0, 0, 0) && !looks, "not while an app holds the receiver");
	probing = false; stuck = true;
	ok(!look(12.8, 0, 0, 0) && gWireFound == WIRE_NOT_LOOKED, "the sampler is busy: no answer");
	stuck = false;
	gWireFound = WIRE_NOT_LOOKED; level = 0; hum = noise = 0; looks = 0; reg[0x30] = 0xBFF1;
	RXIN_Need(); ok(looks == 2 && gWireFound == WIRE_NONE, "AUTO without an answer looks once");
	RXIN_Need(); ok(looks == 2, "and not again");
	gWireFound = WIRE_NOT_LOOKED; probing = true; for (int i = 0; i < 20; i++) RXIN_Need();
	probing = false; reg[0x30] = 0xBFF1; RXIN_Need(); ok(gWireFound == WIRE_NONE, "refused for a while, then it looks"); looks = 2;
	gRxAudio = RX_AUDIO_WIRE; gWireFound = WIRE_NOT_LOOKED; RXIN_Need(); ok(looks == 2, "WIRE by hand: no look on the main screen");
	gRxAudio = RX_AUDIO_AUTO;
	level = 12.8; shown[0] = 0; ok(!RXIN_Open("P25", true) && strstr(shown, "STARTING P25|") && strstr(shown, "|WIRE MOD DETECTED|") && !strstr(shown, "NO VOICE"), "P25 opens with the wire");
	puts(shown);
	level = 0; shown[0] = 0; ok(RXIN_Open("P25", true) && strstr(shown, "NO WIRE MOD DETECTED|USING INTERNAL INPUT|") && strstr(shown, "NO VOICE ON SPEAKER"), "P25 opens without it: looked for again, and no voice is said");
	puts(shown);
	shown[0] = 0; ok(RXIN_Open("SSTV", false) && !strstr(shown, "VOICE"), "SSTV has no voice to miss");
	gRxAudio = RX_AUDIO_WIRE; shown[0] = 0; ok(!RXIN_Open("P25", true) && strstr(shown, "RX AUDIO SET TO WIRE"), "WIRE by hand without a wire says so");
	puts(fails ? "rxinput_host: FAILED" : "rxinput_host: all passed");
	return fails != 0;
}
