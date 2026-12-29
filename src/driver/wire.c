/* Open-UV5R-Mini: the receive-audio wire on Timer 1's interrupt. See driver/wire.h. */
#include "driver/wire.h"
#include "bsp/ac695n.h"
#include "driver/gpio.h"
#include "driver/irq.h"
#include "driver/system.h"
#include "app/rxinput.h"
#if APP_FM_ENABLE
#include "platform/jl_sdk/fmrx.h"
#endif

#ifdef WIRE_HOST_TEST
/* tests/analog_host.c: the timer and ADC registers are words in the test, not the chip's. Nothing else changes. */
static volatile uint32_t s_t1_con, s_t1_cnt, s_t1_prd, s_adc_con, s_adc_res;
#define T1_CON  s_t1_con
#define T1_CNT  s_t1_cnt
#define T1_PRD  s_t1_prd
#define ADC_CON s_adc_con
#define ADC_RES s_adc_res
#define NOW()   ((uint16_t)SYSTEM_Raw())
#else
#define T1_CON  REG32(0x001E0500u)       /* as Timer 2 and 3 (driver/system.c): bit 0 count, bits 2-3 = 2 the crystal, 4-7 divider, */
#define T1_CNT  REG32(0x001E0504u)       /* bit 14 clears the interrupt */
#define T1_PRD  REG32(0x001E0508u)
#define ADC_CON REG32(0x001E3100u)
#define ADC_RES REG32(0x001E3104u)
#define NOW()   ((uint16_t)REG32(0x001E0604u))   /* Timer 2, the clock behind SYSTEM_Raw (driver/system.c); free running */
#endif
#define IRQ_TIMER1 5
#define PC6     IO_PORTC(6)
#define CH      11u                      /* PC6's SAR channel (JieLi's adc_api.h) */
#define CH_AUDIO 15u                     /* internal source selected by FMGLUE_RxMux */
#define WORD    (0x004Au | (s_internal ? CH_AUDIO : CH) << 8)   /* divider 2, no start delay */
#define PRD     (24000000u / 4u / WIRE_RATE - 1u)   /* the timer counts PRD + 1 ticks a period: without the -1 the wire ran
                                                       0.4 % slow, and P25 over it lost a third of its voice (2026-12-11) */

static volatile WireTap_t s_tap;
uint8_t gRxAudio, gWireFound;
static bool s_internal;
static int32_t s_rest, s_x1, s_y;        /* bass() */
void (*volatile gWireAfter)(void);
static volatile bool      s_paused;
static volatile uint32_t  s_count, s_filled;
static int16_t            s_blk[WIRE_BLOCK], s_last;
static uint8_t            s_n;
static uint32_t           s_paused_at;
static uint16_t           s_at;          /* NOW() at the last interrupt */
static int32_t            s_late;        /* how far the samples are behind the clock: a whole one is SYSTEM_TicksPerSec() */

/* The internal input hears the receiver through a capacitor: a first-order high-pass at 117 Hz (tones of 20 to 5000 Hz on one NRF
 * radio, 2026-12-28; the fit is within 1 %). 4-level FSK needs what lies below: P25 found every frame and read 12 % of them,
 * with this 82 %. It undoes the high-pass down to about 8 Hz, after the rest level is taken off:
 * y[n] = (1 - 1/512) y[n-1] + x[n] - a x[n-1], a = exp(-2 pi 117 / 24000) = 1 - 1977/65536. In 16ths of the samples' units. */
static int16_t bass(int16_t in)
{
	int32_t x, y;

	if (!s_count) {
		s_rest = (int32_t)in * 4096;
		s_x1 = s_y = 0;
	}
	x = (int32_t)in * 16 - (s_rest >> 8);
	s_rest += ((int32_t)in * 4096 - s_rest) >> (s_count < 4096u ? 9 : 13);   /* quickly at first, then a third of a second */
	s_y += x - s_x1 + (int32_t)((int64_t)s_x1 * 1977 >> 16) - (s_y >> 9);
	s_x1 = x;
	y = s_y >> 4;
	return (int16_t)(y > 32767 ? 32767 : y < -32768 ? -32768 : y);
}

static void put(int16_t v)
{
	WireTap_t t = s_tap;

	s_last = v;
	s_blk[s_n++] = s_internal ? bass(v) : v;
	s_count++;
	if (s_n == WIRE_BLOCK) {
		s_n = 0;
		if (t)
			t(s_blk, WIRE_BLOCK);
		if (gWireAfter)
			gWireAfter();
	}
}

/* An interrupt held off for longer than a sample loses the ones in between: with Bluetooth on, about 10 every 100 ms (its
 * advertising). A DMR burst was then read some symbols off and the voice lost (one NRF radio, 2026-12-26). The last value
 * goes in their place, so the timing stays. */
static void catch_up(void)
{
	uint16_t now = NOW();
	int32_t one = (int32_t)SYSTEM_TicksPerSec();

	s_late += (int32_t)((uint32_t)(uint16_t)(now - s_at) * WIRE_RATE) - one;
	s_at = now;
	if (s_late < -one)
		s_late = -one;
	for (; s_late >= one; s_late -= one) {
		put(s_last);
		s_filled++;
	}
}

static IRQ_HANDLER void t1_irq(void)
{
	T1_CON |= 1u << 14;
	if (s_paused)
		return;
	catch_up();
	put((int16_t)(((int)(ADC_RES & 0x3FFu) - 512) * 16));
	ADC_CON |= 0x40u;                    /* the next one, ready long before the next interrupt */
}

static void adc_on(void)
{
#ifndef WIRE_HOST_TEST
	if (!s_internal) {
		GPIO_Port_t *q = GPIO_PIN_TO_PORT(PC6);
		uint32_t m = GPIO_PIN_TO_BIT(PC6);
		q->DIR |= m;                    /* input, no pulls, never drive the wire */
		q->PU &= ~m;
		q->PD &= ~m;
		q->DIE &= ~m;
	}
#endif
	ADC_CON = WORD;
	ADC_CON |= 0x10u;
	ADC_CON |= 0x40u;
}

#if APP_FM_ENABLE
static bool chosen_internal(void)
{
	return gRxAudio == RX_AUDIO_INTERNAL || (gRxAudio == RX_AUDIO_AUTO && gWireFound == WIRE_NONE);
}
#endif

static bool start(WireTap_t tap, bool selectable)
{
	if (s_tap || !tap)
		return false;
#if APP_FM_ENABLE
	if (selectable && chosen_internal()) {
		if (!FMRX_RxTap(true))
			return false;
		s_internal = true;
	}
#else
	(void)selectable;
#endif
	s_n = 0;
	s_count = s_filled = 0;
	s_last = 0;
	s_paused = false;
	adc_on();
	if (!IRQ_GlobalIsOn())
		IRQ_InitKeep();                  /* every interrupt off first, as driver/system.c's rest does */
	s_tap = tap;
	T1_CON = 1u << 14;
	T1_CNT = 0;
	T1_PRD = PRD;
	T1_CON = 1u << 0 | 2u << 2 | 1u << 4;    /* count, the crystal, divide by 4 */
	s_at = NOW();
	s_late = 0;
	WIRE_Irq();
	return true;
}

void WIRE_Irq(void)
{
	if (!s_tap)
		return;
	IRQ_Request(IRQ_TIMER1, 3, t1_irq);
	IRQ_GlobalOn();
}

bool WIRE_Start(WireTap_t tap) { return start(tap, false); }
bool WIRE_StartRx(WireTap_t tap) { return start(tap, true); }

static bool internal(void)
{
#if APP_FM_ENABLE
	return s_tap ? s_internal : chosen_internal();
#else
	return false;
#endif
}

const RxAudioFeature_t RX_AUDIO_FEATURE = {
	.size = sizeof(RxAudioFeature_t),
	.rev = RX_AUDIO_FEATURE_REV,
#if APP_FM_ENABLE
	.start = APP_WireStartRx,             /* decoder clock, unlike the analog ring and Listen */
#else
	.start = WIRE_StartRx,
#endif
	.internal = internal,
	.open = RXIN_Open,
};

void WIRE_Stop(void)
{
	if (!s_tap)
		return;
	IRQ_Free(IRQ_TIMER1);
	T1_CON = 1u << 14;
#if APP_FM_ENABLE
	if (s_internal) {
		FMRX_RxTap(false);
		s_internal = false;
	}
#endif
	s_tap = 0;                           /* the global enable stays on: every other source is off, or someone else's */
}

bool WIRE_On(void) { return s_tap != 0; }
bool WIRE_OnInternal(void) { return s_tap && s_internal; }
uint32_t WIRE_Count(void) { return s_count; }
uint32_t WIRE_Filled(void) { return s_filled; }

bool WIRE_Pause(void)
{
	if (!s_tap || s_paused)
		return false;
	s_paused = true;
	s_paused_at = SYSTEM_Raw();
	return true;
}

void WIRE_Resume(bool was)
{
	uint32_t n;

	if (!was)
		return;
	n = (uint32_t)(((uint64_t)(SYSTEM_Raw() - s_paused_at) * WIRE_RATE) / SYSTEM_TicksPerSec());
	ADC_CON = WORD;                      /* the channel back, the first result after a switch thrown away */
	ADC_CON |= 0x10u;
	ADC_CON |= 0x40u;
	for (uint32_t g = 0; !(ADC_CON & 0x80u) && g < 10000u; g++)
		;
	(void)ADC_RES;
	ADC_CON |= 0x40u;
	{
		uint32_t irq = IRQ_Save();
		for (uint32_t i = 0; i < n && i < WIRE_RATE / 10u; i++) {   /* the missed ones: the last value, so the timing stays */
			put(s_last);
			s_filled++;
		}
		if (n < WIRE_RATE / 10u)     /* the next interrupt makes up the rest: the wait above, and what the division left */
			s_late -= (int32_t)(n * SYSTEM_TicksPerSec());
		else {
			s_at = NOW();
			s_late = 0;
		}
		s_paused = false;
		IRQ_Restore(irq);
	}
}
