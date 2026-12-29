/* Open-UV5R-Mini: FM broadcast transmitter on JieLi's fm_emitter (platform/jl_sdk/fmtx.h). */
#include "platform/jl_sdk/fmtx.h"
#include "platform/jl_sdk/fmrx.h"
#include "bsp/ac695n.h"
#include "driver/gpio.h"
#include "driver/irq.h"
#include "driver/system.h"
#include "board.h"

extern void fm_emitter_set_ch(uint8_t ch);
extern void fm_emitter_init(void);
extern void fm_emitter_set_freq(uint16_t fre);
extern void fm_emitter_set_power(uint8_t level);
extern void fm_emitter_set_data_cb(int (*cb)(void *buf, int len));
extern void fmtx_off(void);
extern void FMGLUE_HeapReset(void);
#if BT_LE_ENABLE
#include "platform/jl_sdk/bt_le.h"
#define BT_ON() BTLE_IsOn()
#else
#define BT_ON() false
#endif

#define FMTX_IRQ   47u
#define FMTX_PORT  1u                    /* PB11 (fmtx.h: PB10 would switch the radio off) */
#define CLK_CON1   REG32(0x001E0010u)

static bool              s_open;
static volatile uint32_t s_irqs, s_frames;
static uint32_t          s_frames_was, s_rate;
static volatile uint8_t  s_what = FMTX_CARRIER;
static volatile bool     s_key;
static volatile uint32_t s_step;          /* phase step, 16.16 of the 64-entry table */
static uint32_t          s_phase;
static uint16_t          s_hz = 1000;

/* one sine period, 64 points, about half full scale (FM deviation follows the amplitude: not measured) */
static const int16_t SINE[64] = {
	0, 1607, 3196, 4750, 6250, 7680, 9024, 10264, 11384, 12371, 13213, 13899, 14421, 14774, 14953, 14953,
	14774, 14421, 13899, 13213, 12371, 11384, 10264, 9024, 7680, 6250, 4750, 3196, 1607, 0, -1607, -3196,
	-4750, -6250, -7680, -9024, -10264, -11384, -12371, -13213, -13899, -14421, -14774, -14953, -14953, -14774,
	-14421, -13899, -13213, -12371, -11384, -10264, -9024, -7680, -6250, -4750, -3196, -1607, 0, 1607, 3196, 4750,
};

static void step_for(void)
{
	uint32_t rate = s_rate ? s_rate : 44100u;     /* a guess until measured */
	s_step = (uint32_t)(((uint64_t)s_hz * 64u << 16) / rate);
}

/* from fmtx_isr (interrupt 47): 512 bytes = 128 frames of left, right */
static int fill(void *buf, int len)
{
	int16_t *p = buf;
	int n = len / 4;
	bool sound = s_what == FMTX_TONE || (s_what == FMTX_MORSE && s_key);

	s_irqs++;
	if (s_what == FMTX_APP && gFmSource) {
		int16_t m[128];

		if (n > 128)
			n = 128;
		gFmSource(m, (uint32_t)n);
		for (int i = 0; i < n; i++)
			p[2 * i] = p[2 * i + 1] = m[i];
		s_frames += (uint32_t)n;
		return len;
	}
	for (int i = 0; i < n; i++) {
		int16_t v = 0;
		if (sound) {
			v = SINE[(s_phase >> 16) & 63u];
			s_phase += s_step;
		}
		p[2 * i] = v;
		p[2 * i + 1] = v;
	}
	s_frames += (uint32_t)n;
	return len;
}

bool FMTX_Open(uint32_t khz, uint8_t power)
{
	if (s_open)
		return true;
	if (FMRX_IsOpen())
		return false;                    /* one FM block: receiver or transmitter */
	s_irqs = s_frames = s_frames_was = s_rate = 0;
	s_phase = 0;
	step_for();
	FMGLUE_HeapReset();
	if (!BT_ON())
		IRQ_Init();
	/* the radio block's clocks and supply, as fmrx.c sets them for receiving (stock sub_01E0173E, sub_01E699A6) */
	CLK_CON1 &= ~(3u << 14 | 3u << 18 | 3u << 20);
	P33_Write(6, (uint8_t)((P33_Read(6) & ~7u) | 7u));
	FMRX_ClockFast();
	fm_emitter_set_data_cb(fill);
	fm_emitter_set_ch(FMTX_PORT);
	IRQ_GlobalOn();
	fm_emitter_init();
	s_open = true;
	FMTX_SetPower(power);
	FMTX_Tune(khz);
	return true;
}

void FMTX_Close(void)
{
	if (!s_open)
		return;
	s_open = false;
	fmtx_off();
	IRQ_Free(FMTX_IRQ);
	fm_emitter_set_data_cb(0);
	{                                    /* PB11 back to what board init made it: an input, digital */
		GPIO_Port_t *b = GPIOB;
		b->DIR |= 1u << 11;
		b->DIE |= 1u << 11;
	}
	if (!BT_ON())                        /* Bluetooth needs the fast clock: its links drop without it */
		FMRX_ClockBack();
	FMGLUE_HeapReset();
}

bool FMTX_IsOpen(void) { return s_open; }

bool FMTX_Tune(uint32_t khz)
{
	if (!s_open || khz < FMTX_MIN_KHZ || khz > FMTX_MAX_KHZ)
		return false;
	fm_emitter_set_freq((uint16_t)(khz / 100u));
	return true;
}

void FMTX_SetPower(uint8_t p)
{
	if (s_open)
		fm_emitter_set_power(p > FMTX_POWER_MAX ? FMTX_POWER_MAX : p);
}

void FMTX_SetAudio(uint8_t what, uint16_t hz)
{
	s_what = what;
	if (hz) {
		s_hz = hz;
		step_for();
	}
}

void FMTX_Key(bool on) { s_key = on; }
bool FMTX_IsKeyed(void) { return s_open && s_key; }
uint32_t FMTX_Irqs(void) { return s_irqs; }
uint32_t FMTX_RateHz(void) { return s_rate; }

void FMTX_Second(void)
{
	uint32_t f = s_frames;
	s_rate = f - s_frames_was;
	s_frames_was = f;
	if (s_rate)
		step_for();
}

bool FMTX_PowerSense(void)
{
	GPIO_Port_t *b = GPIOB;
	uint32_t was = IRQ_Save(), dir = b->DIR, die = b->DIE;
	bool high;

	b->DIR = dir | 1u << 11;             /* an input for a moment */
	b->DIE = die | 1u << 11;
	SYSTEM_DelayUs(20);
	high = (b->IN & 1u << 11) != 0;
	b->DIR = dir;
	b->DIE = die;
	IRQ_Restore(was);
	return high;
}
