// FM POP: a measurement, not for the list. FM RADIO's dual watch moves the radio chip from one side's frequency to the other's about seven
// times a second, and each move could be heard as a pop (issue 245). On a radio with the receive-audio wire (docs/RX-WIRE.md) this
// says how far the chip's audio output jumps at a move, for several ways to move it. The output is muted, as while FM RADIO plays.
// Receive only. From a PC: open FMPOP, then `!app r` (tools/radiomon.py).
//   @p WAY  the ways below   jump: the furthest from rest in 90 ms, mean of the moves, converter steps x 16   worst   area
//           on, off: the RSSI register 80 ms after a move to 162.400 and to 162.100 MHz, so that it is seen whether the move worked
#define APP_NEEDS "SYS_Feature"
#include "app/userapp.h"
#include "app/monitor.h"
#include "driver/bk4819.h"
#include "driver/system.h"
#include "bsp/ac695n.h"

#define N     2400u                                      // samples of one move: 10 ms before, 90 after
#define BEFORE 240u
#define MOVES 16u

void *malloc(size_t n);
void free(void *p);
static int16_t *s_x;
static volatile uint32_t s_n;

static void tap(const int16_t *x, uint32_t n)
{
	for (; n && s_n < N; n--)
		s_x[s_n++] = *x++;
}

static void freq(uint32_t f)
{
	BK4819_WriteRegister(0x38, (uint16_t)f);
	BK4819_WriteRegister(0x39, (uint16_t)(f >> 16));
}

// all of RADIO_ProbeWatch's writes for a move between a side on VHF and one on UHF; keep: the audio output stays on
static void bands(bool uhf, bool keep)
{
	uint16_t r = (uint16_t)(BK4819_ReadRegister(0x33) & ~0x2020u);

	if (uhf)
		GPIOC->OUT &= ~(1u << 7);
	else
		GPIOC->OUT |= 1u << 7;
	BK4819_WriteRegister(0x33, (uint16_t)(r | (uhf ? 0x0020u : 0u)));
	freq(uhf ? 46490000u : 15517250u);
	BK4819_WriteRegister(0x43, uhf ? BK4819_ReadRegister(0x43) : 0x3028);
	BK4819_WriteRegister(0x51, 0);
	if (!keep)
		BK4819_WriteRegister(0x37, BK4819_ReadRegister(0x37));
	BK4819_WriteRegister(0x30, keep ? 0x0200 : 0);
	BK4819_WriteRegister(0x30, 0xBFF1);
	BK4819_WriteRegister(0x78, BK4819_ReadRegister(0x78));
}

static void move(unsigned way, uint32_t f)
{
	switch (way) {
	case 0: return;                                      // nothing: the noise of the measurement
	case 1: freq(f); break;                              // the frequency alone
	case 2: freq(f); BK4819_WriteRegister(0x37, BK4819_ReadRegister(0x37)); BK4819_WriteRegister(0x30, 0); BK4819_WriteRegister(0x30, 0xBFF1); break;   // as now
	case 3: freq(f); BK4819_WriteRegister(0x30, 0x0200); BK4819_WriteRegister(0x30, 0xBFF1); break;   // the audio output stays on
	case 4: freq(f); BK4819_WriteRegister(0x30, 0x3FF1); BK4819_WriteRegister(0x30, 0xBFF1); break;   // only the VCO's calibration again
	case 6: bands(f == 16210000u, false); break;         // between the bands: as now,
	case 7: bands(f == 16210000u, true); break;          // and with the audio output on
	case 5: freq(f); BK4819_WriteRegister(0x30, 0x3F01); BK4819_WriteRegister(0x30, 0xBFF1); break;   // and the PLL
	}
}

static bool command(const char *s)
{
	char b[120], *o;

	if (*s != 'r' || !(s_x = malloc(N * 2u)))
		return false;
	RADIO_ProbeBegin();
	RADIO_ProbeListen(16240000u);
	RADIO_ProbeListen(0);
	for (unsigned round = 0; round < 2u; round++)
		for (unsigned way = 0; way < 8u; way++) {
			int32_t sum = 0, worst = 0, area = 0, on = 0, off = 0;
			move(2, 16210000u);
			SYSTEM_DelayMs(100);
			for (unsigned k = 0; k < MOVES; k++) {
				int32_t mean = 0, top = 0, a = 0;
				s_n = 0;
				if (!WIRE_Start(tap)) {
					MON_Line("@p no wire sampler");
					goto end;
				}
				for (unsigned t = 0; t < 50u && s_n < BEFORE; t++)
					SYSTEM_DelayMs(1);
				move(way, k & 1u ? 16210000u : 16240000u);
				for (unsigned t = 0; t < 150u && s_n < N; t++)
					SYSTEM_DelayMs(1);
				WIRE_Stop();
				if (k & 1u)
					off += BK4819_ReadRegister(0x67) & 0x1FF;
				else
					on += BK4819_ReadRegister(0x67) & 0x1FF;
				for (unsigned i = 0; i < BEFORE - 32u; i++)
					mean += s_x[i];
				mean /= (int32_t)(BEFORE - 32u);
				for (unsigned i = BEFORE - 32u; i < N; i++) {
					int32_t d = s_x[i] - mean;
					d = d < 0 ? -d : d;
					a += d;
					if (d > top)
						top = d;
				}
				sum += top;
				area += a / (int32_t)(N - BEFORE);
				if (top > worst)
					worst = top;
				SYSTEM_WatchdogClear();
			}
			o = PutInt(Put(b, "@p "), (int)way);
			o = PutInt(Put(o, " jump "), (int)(sum / (int32_t)MOVES));
			o = PutInt(Put(o, " worst "), (int)worst);
			o = PutInt(Put(o, " area "), (int)(area / (int32_t)MOVES));
			o = PutInt(Put(o, " on "), (int)(on * 2 / (int32_t)MOVES));
			PutInt(Put(o, " off "), (int)(off * 2 / (int32_t)MOVES));
			MON_Line(b);
		}
end:
	bands(false, false);
	move(2, 16240000u);
	RADIO_ProbeEnd();
	free(s_x);
	s_x = 0;
	MON_Line("@p done");
	return true;
}

static void enter(void) { gMonApp = command; }
static void leave(void) { gMonApp = 0; }
static AppsResult_t key(KEY_Code_t k) { return k == KEY_ACT_EXIT ? APPS_EXIT : APPS_STAY; }
static AppsResult_t tick(bool full)
{
	if (full)
		Clear("FMPOP", 0), Print(0, "FROM THE PC: !app r", COLOR_TEXT);
	return APPS_STAY;
}
USER_APP_RX("FMPOP", enter, key, tick, leave, "EXIT  LEAVE");
