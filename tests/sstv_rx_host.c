/* Optional analog_host.py --sstv test. Inject synthetic 10-bit samples into the
 * real timer handler, through the app ring into OK1CDJ's unmodified decoder.
 * The analog path, Bluetooth and real interrupt timing are not simulated. */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include "app/io.h"
#include "board.h"
#include "driver/wire.h"
#include "sstv_link.h"

extern void sample(uint16_t adc);
void IO_HostConfig(uint8_t pin, uint8_t mode) { assert(pin == PIN_WIRE && mode == IO_MODE_IN); }
bool IO_HostRead(uint8_t pin) { (void)pin; return false; }
void IO_HostWrite(uint8_t pin, bool high) { (void)pin; (void)high; assert(0); }
void FMRX_ClockBack(void) { assert(0); }
void SYSTEM_SetTicksPerSec(uint32_t rate) { (void)rate; assert(0); }

static Sstv_t rx;
static SstvLink_t link_state;
static int16_t ring[128];
static unsigned rows, good, samples;
static double phase;
static uint64_t usec;

void SSTV_Out(uint8_t type, const uint8_t *frame, unsigned n) { (void)type; (void)frame; (void)n; }
void SSTV_OutRow(uint16_t row, const uint8_t *rgb)
{
	assert(row == rows++);
	/* Red component of two gray pixels, away from the transition. */
	if ((rgb[2 * 24 + 1] >> 3) < 6 && (rgb[2 * 96 + 1] >> 3) > 25)
		good++;
}

static void tone(unsigned hz, unsigned duration)
{
	usec += duration;
	unsigned end = (unsigned)((usec * WIRE_RATE + 500000) / 1000000);
	while (samples < end) {
		sample((uint16_t)lround(402 + 90 * sin(phase)));
		phase += hz * (6.283185307179586 / WIRE_RATE);
		samples++;
		if (samples % WIRE_BLOCK == 0)
			SSTV_Feed(&rx, ring + (samples - WIRE_BLOCK) % 128, WIRE_BLOCK);
	}
}

static void gray(unsigned us)
{
	tone(1500, us / 2);
	tone(2300, us / 2);
}

static void picture(bool pd)
{
	unsigned vis = pd ? 95 : 8, parity = 0;
	rows = good = samples = 0;
	usec = 0;
	phase = 0;
	SSTV_Init(&rx, SSTV_RGB_W);
	SSTV_LinkInit(&link_state, SSTV_F_RGB565, 0);
	IO_Open(&rx);
	assert(IO_Claim(PIN_WIRE, IO_MODE_IN));
	assert(IO_AnalogStream(PIN_WIRE, WIRE_RATE, ring, 128));
	tone(1900, 300000);
	tone(1200, 10000);
	tone(1900, 300000);
	tone(1200, 30000);
	for (unsigned i = 0; i < 7; i++, vis >>= 1) {
		parity ^= vis & 1;
		tone(vis & 1 ? 1100 : 1300, 30000);
	}
	tone(parity ? 1100 : 1300, 30000);
	tone(1200, 30000);
	for (unsigned i = 0; i < (pd ? 248u : 240u); i++) {
		if (pd) {
			tone(1200, 20000);
			tone(1500, 2080);
			gray(121600);
			tone(1900, 243200);
			gray(121600);
		} else {
			tone(1200, 9000);
			tone(1500, 3000);
			gray(88000);
			tone(i & 1 ? 2300 : 1500, 4500);
			tone(1900, 1500);
			tone(1900, 44000);
		}
	}
	tone(1900, 300000);
	SSTV_Stop(&rx);
	IO_Reset(&rx);
	assert(!WIRE_On());
	printf("%s: %u display rows, %u with black left and white right\n", pd ? "PD120" : "Robot 36", rows, good);
	assert(rows == (pd ? 99u : 96u) && good == rows);
}

void sstv_test(void)
{
	gRxAudio = RX_AUDIO_INTERNAL;
	picture(false);
	picture(true);
}
