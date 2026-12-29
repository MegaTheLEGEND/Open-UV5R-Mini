/* Listen on the main screen (src/app/audiolink.c, AUDIO_Tick): which input it takes, and when it looks for the wire. tests/listen_host.py */
#include <stdio.h>
#include "app/audiolink.h"
#include "driver/wire.h"
#include "radio/radio.h"

static RadioState_t state;
static bool looked, wire_taken;
static int bad;
bool WIRE_StartRx(WireTap_t f) { (void)f; wire_taken = true; if (!looked) { bad++; printf("FAIL the sound starts before the look for the wire\n"); } return true; }
void WIRE_Stop(void) { wire_taken = false; }
bool WIRE_On(void) { return wire_taken; }
void RXIN_Need(void) { looked = true; }
RadioState_t RADIO_State(void) { return state; }
static void ok(bool c, const char *w) { printf("%s %s\n", c ? "ok  " : "FAIL", w); bad += !c; }
int main(void)
{
	state = RADIO_RX_OPEN;
	AUDIO_Tick(true); ok(!looked && !wire_taken, "nobody listens: nothing");
	AUDIO_Start(); AUDIO_Tick(true); ok(looked && wire_taken, "Listen while a station is on: looked, and it sounds");
	state = RADIO_RX; AUDIO_Tick(true); ok(!wire_taken, "the station ends: the input is given back");
	state = RADIO_RX_OPEN; AUDIO_Tick(false); ok(!wire_taken, "not under an app");
	AUDIO_Tick(true); ok(wire_taken, "back on the main screen");
	AUDIO_Stop(); ok(!wire_taken, "Listen off");
	state = RADIO_TX; looked = false; AUDIO_Start(); AUDIO_Tick(true); ok(!looked && !wire_taken, "not while transmitting");
	return bad != 0;
}
