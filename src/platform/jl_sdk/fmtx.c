/* Open-UV5R-Mini: FM broadcast transmitter on JieLi's fm_emitter (platform/jl_sdk/fmtx.h). */
#include "platform/jl_sdk/fmtx.h"
#include "platform/jl_sdk/fmrx.h"
#include "bsp/ac695n.h"
#include "driver/gpio.h"
#include "driver/irq.h"
#include "driver/system.h"
#include "board.h"
#include "driver/adc.h"
#include "radio/voice.h"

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

/* --- the mic: Timer 1 (JieLi's JL_TIMER1; stock's tick, nothing of ours): CON bit 0 count, bits 2-3 = 2 crystal, bits
 * 4-7 = 1 divide by 4, bit 14 clear pending (as driver/system.c, fmrx.c). Interrupt 5. */
#define T1_CON     REG32(0x001E0500u)
#define T1_CNT     REG32(0x001E0504u)
#define T1_PRD     REG32(0x001E0508u)
#define T1_RUN     (1u << 0 | 2u << 2 | 1u << 4)
#define T1_IRQ     5u
#define CAL_FILLS  16u                   /* buffers the timer's clock is measured over */
#define UP         4u                    /* frames to a mic sample */
static Voice_t           s_voice;
static volatile uint32_t s_cal_n, s_cal_ticks;
static uint16_t          s_cal_last;
static volatile bool     s_mic, s_mic_run;
static volatile uint16_t s_lo, s_hi, s_cross;
static int32_t           s_mean;
static bool              s_above;
static FmtxMic_t         s_seen;
static uint32_t          s_wr_was;

static IRQ_HANDLER void mic_isr(void)
{
	uint16_t v;

	T1_CON |= 1u << 14;
	if (!ADC_FastTake(&v))
		return;
	VOICE_Put(&s_voice, v);
	if (v < s_lo)
		s_lo = v;
	if (v > s_hi)
		s_hi = v;
	s_mean += ((int32_t)(v << 8) - s_mean) >> 8;
	if (s_above ? (int32_t)v + 3 < s_mean >> 8 : (int32_t)v > (s_mean >> 8) + 3) {
		s_above = !s_above;
		s_cross++;
	}
}

static void mic_stop(void)
{
	s_mic = false;
	T1_CON = 1u << 14;
	IRQ_Free(T1_IRQ);
	s_mic_run = false;
	ADC_FastOff();
}

static void mic_start(void)
{
	mic_stop();
	VOICE_Reset(&s_voice);
	s_cal_n = s_cal_ticks = s_wr_was = 0;
	s_lo = 1023;
	s_hi = s_cross = 0;
	s_mean = 512 << 8;
	s_above = false;
	s_seen = (FmtxMic_t){ 0, 0, 0, 0 };
	T1_CNT = 0;
	T1_PRD = 0xFFFFu;
	T1_CON = T1_RUN;                     /* counts freely while it is measured */
	ADC_Init();
	ADC_FastOn(ADC_CH_PA1);
	s_mic = true;
}

/* from fill: the timer's ticks over some buffers give the period for a quarter of the frame rate */
static void mic_measure(int n)
{
	uint16_t t = (uint16_t)T1_CNT;

	if (s_cal_n)
		s_cal_ticks += (uint16_t)(t - s_cal_last);
	s_cal_last = t;
	if (++s_cal_n <= CAL_FILLS)
		return;
	t = (uint16_t)(s_cal_ticks * UP / (CAL_FILLS * (uint32_t)n));
	if (t < 16u)                         /* the timer does not count: no mic */
		return;
	T1_CON = 1u << 14;
	T1_CNT = 0;
	T1_PRD = t;
	IRQ_Request(T1_IRQ, 5, mic_isr);     /* above the transmitter's own (4) */
	T1_CON = T1_RUN;
	s_mic_run = true;
}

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
	s_frames += (uint32_t)n;
	if (s_mic) {
		if (!s_mic_run)
			mic_measure(n);
		VOICE_Get(&s_voice, p, (unsigned)n, UP);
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
	mic_stop();
	fmtx_off();
	IRQ_Free(FMTX_IRQ);
	fm_emitter_set_data_cb(0);
	{                                    /* PB11 back to what board init made it: an input, digital */
		GPIO_Port_t *b = GPIOB;
		b->DIR |= 1u << 11;
		b->DIE |= 1u << 11;
	}
	FMRX_ClockBack();
	FMGLUE_HeapReset();
}

bool FMTX_IsOpen(void) { return s_open; }

bool FMTX_Tune(uint32_t khz)
{
	if (!s_open || khz < FMTX_MIN_KHZ || khz > FMTX_MAX_KHZ)
		return false;
	if (s_mic)                           /* the library may use the converter */
		mic_stop();
	fm_emitter_set_freq((uint16_t)(khz / 100u));
	if (s_what == FMTX_MIC)
		mic_start();
	return true;
}

void FMTX_SetPower(uint8_t p)
{
	if (s_open)
		fm_emitter_set_power(p > FMTX_POWER_MAX ? FMTX_POWER_MAX : p);
}

void FMTX_SetAudio(uint8_t what, uint16_t hz)
{
	if (what != s_what && s_open) {
		mic_stop();
		if (what == FMTX_MIC)
			mic_start();
	}
	s_what = what;
	if (hz) {
		s_hz = hz;
		step_for();
	}
}

void FMTX_Key(bool on) { s_key = on; }
uint32_t FMTX_Irqs(void) { return s_irqs; }
uint32_t FMTX_RateHz(void) { return s_rate; }

void FMTX_Second(void)
{
	uint32_t f = s_frames;
	s_rate = f - s_frames_was;
	s_frames_was = f;
	if (s_rate)
		step_for();
	if (s_mic) {
		uint32_t w = s_voice.wr;
		s_seen = (FmtxMic_t){ s_lo, s_hi, s_cross, (uint16_t)(w - s_wr_was) };
		s_wr_was = w;
		s_lo = 1023;
		s_hi = s_cross = 0;
	}
}

void FMTX_Mic(FmtxMic_t *m) { *m = s_seen; }

void FMTX_MicSamples(uint16_t *v, unsigned n)
{
	uint32_t w = s_voice.wr;

	for (unsigned i = 0; i < n; i++)
		v[i] = w >= n ? s_voice.ring[(w - n + i) & (VOICE_RING - 1u)] : 0;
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
