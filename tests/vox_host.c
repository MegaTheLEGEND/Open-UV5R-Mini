/* PC test of vox_tick (src/app/app.c, cut out by tests/vox_host.py) with src/radio/vox.c. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "lang/lang.h"
#include "radio/vox.h"

#ifdef __APPLE__
#define section(name) section("__DATA," name)
#endif

#define APP_TICK_MS 10u
#define ADC_CH_PA1  1
#define DEBUG_ON    0
#define COLOR_WARN  0
typedef enum { SCREEN_MAIN, SCREEN_MENU } Screen_t;
typedef enum { RADIO_RX, RADIO_TX } RadioState_t;

static struct { uint8_t raw[64]; } gStock;
static bool s_ptt_armed, s_tscan, scanning;
static Screen_t s_screen;
static RadioState_t state;
static unsigned mic, starts, ends;
static bool s_vox_tx;                    /* app.c keeps it in .ram2 */

static bool SCAN_Active(void) { return scanning; }
static RadioState_t RADIO_State(void) { return state; }
static bool RADIO_StartVoice(void) { if (state == RADIO_TX) return false; state = RADIO_TX; starts++; return true; }
static void RADIO_EndTx(void) { if (state == RADIO_TX) ends++; state = RADIO_RX; }
static uint16_t ADC_Read(int ch, int n) { (void)ch; (void)n; return (uint16_t)(mic << 2); }
static bool UPD_Busy(void) { return false; }
static bool tx_busy_locked(void) { return false; }
static bool tx_batt_locked(void) { return false; }
static void dw_end(void) {}
static void note(const char *t, uint16_t c) { (void)t; (void)c; }

#include "vox_tick.h"

static int fails;
static void ok(bool c, const char *what) { fails += !c; printf("%s %s\n", c ? "ok  " : "FAIL", what); }

static void run(unsigned n) { while (n--) vox_tick(false); }

static void fresh(void)
{
	state = RADIO_RX;
	s_screen = SCREEN_MAIN;
	s_ptt_armed = true;
	s_tscan = scanning = false;
	s_vox_tx = false;
	gStock.raw[0x3A] = 1;
	gStock.raw[0x02] = 3;
	gStock.raw[0x20] = 0;                    /* 0.5 s */
	mic = starts = ends = 0;
}

static void keyed(void)
{
	fresh();
	mic = 200;
	run(1);
	mic = 0;
}

int main(void)
{
	/* PTT's tail, roger and PTT-ID code: the radio in transmit, PTT let go, a quiet microphone */
	fresh();
	state = RADIO_TX;
	run(500);
	ok(state == RADIO_TX && !ends, "another transmission is not ended");
	mic = 200;
	run(5);
	ok(!starts && !ends, "and VOX does not take it over");

	keyed();
	ok(state == RADIO_TX && starts == 1, "a sound: VOX transmits");
	run(30);
	ok(state == RADIO_TX, "held for the VOX delay");
	run(30);
	ok(state == RADIO_RX && ends == 1, "then ended");

	keyed();
	s_screen = SCREEN_MENU;
	run(1);
	ok(state == RADIO_RX && ends == 1, "the main screen left: ended");
	keyed();
	scanning = true;
	run(1);
	ok(state == RADIO_RX && ends == 1, "a scan: ended");
	keyed();
	gStock.raw[0x3A] = 0;
	run(1);
	ok(state == RADIO_RX && ends == 1, "VOX switched off: ended");

	keyed();
	vox_tick(true);                          /* PTT pressed: the transmission is PTT's now */
	run(500);                                /* and its tail after release */
	ok(state == RADIO_TX && !ends, "PTT takes over: its tail is not cut");

	keyed();
	state = RADIO_RX;                        /* TX TIMEOUT ended it */
	run(1);
	state = RADIO_TX;                        /* then something else transmits */
	s_screen = SCREEN_MENU;
	run(1);
	ok(state == RADIO_TX && !ends, "ended some other way: forgotten");

	printf(fails ? "vox_host: %d FAILED\n" : "vox_host: all passed\n", fails);
	return fails != 0;
}
