/* Open-UV5R-Mini: the pins, the analog input and the clock, for the open app. See app/io.h. */
#include "app/io.h"
#include "app/program.h"
#include "app/updater.h"
#include "board.h"
#include "bt/bt.h"
#include "driver/gpio.h"
#include "driver/system.h"
#include "driver/wire.h"

#ifndef APP_FM_ENABLE
#define APP_FM_ENABLE 0
#endif
#if APP_FM_ENABLE
#include "platform/jl_sdk/fmrx.h"
#endif

/* The pins the core says an app may have. PC6 only: measured free (docs/RE-NOTES.md). A mutation test compiles this
 * file with a different IO_ALLOWED and the pin table test must then fail. */
#ifndef IO_ALLOWED
#define IO_ALLOWED PIN_WIRE
#endif

/* The fast clock's timer rate: 160 MHz / 64 is 2.5 MHz, but that is arithmetic, not a measurement (system.c's
 * Timer 2 is on the crystal outside the FM radio; the FM's own rate is measured against its interrupt, bcast.c).
 * Level 1 is therefore refused in the shipped build until a person measures it on a radio and sets this to 1
 * (testing.md, "PERF"). The host test builds both. */
#ifndef PERF_FAST_MEASURED
#define PERF_FAST_MEASURED 0
#endif

#ifdef IO_HOST_TEST
extern void IO_HostConfig(uint8_t pin, uint8_t mode);
extern bool IO_HostRead(uint8_t pin);
extern void IO_HostWrite(uint8_t pin, bool high);
#endif

/* One byte of state: the build is at the RAM's edge, so the flags are packed (the bss must stay tiny). */
#define F_OPEN   0x01u
#define F_FG     0x02u
#define F_CLAIM  0x04u
#define F_STREAM 0x08u
#define F_FAST   0x10u
#define F_OUT    0x20u
#define F_HIGH   0x40u

static const void      *s_owner;
static int16_t *volatile s_ring;
static volatile uint16_t s_cap, s_w;  /* the app's ring: its length and where the tap writes next */
static volatile int16_t  s_last;      /* the last wire sample */
static uint8_t           s_flags;

/* The input-with-no-pulls configuration PC6 must have. The target and host paths call this same function; the host
 * gives it a GPIO_Port_t in ordinary memory, so the test can inspect DIR, PU, PD and DIE. */
static void pin_input(GPIO_Port_t *q, uint32_t m)
{
	q->DIR |= m;
	q->PU &= ~m;
	q->PD &= ~m;
	q->DIE &= ~m;
}

#ifdef IO_HOST_TEST
GPIO_Port_t io_host_ports[4];
static void pin_apply(uint8_t pin, uint8_t mode) { IO_HostConfig(pin, mode); }
static void pin_apply_input(uint8_t pin)
{
	IO_HostConfig(pin, IO_MODE_IN);
	pin_input(&io_host_ports[pin >> 4], GPIO_PIN_TO_BIT(pin));
}
static bool pin_level(uint8_t pin) { return IO_HostRead(pin); }
static void pin_drive(uint8_t pin, bool high) { IO_HostWrite(pin, high); }
#else
/* An input with no pulls and no digital input: PC6 must never be driven against the radio chip's audio. An output
 * goes through GPIO_ConfigOutput (no pulls). */
static void pin_apply(uint8_t pin, uint8_t mode)
{
	GPIO_Port_t *q = GPIO_PIN_TO_PORT(pin);
	uint32_t     m = GPIO_PIN_TO_BIT(pin);

	if (mode == IO_MODE_IN)
		pin_input(q, m);
	else
		GPIO_ConfigOutput(pin, mode == IO_MODE_OUT_HI);
}

static void pin_apply_input(uint8_t pin) { pin_input(GPIO_PIN_TO_PORT(pin), GPIO_PIN_TO_BIT(pin)); }

static bool pin_level(uint8_t pin) { return GPIO_CheckBit(pin); }
static void pin_drive(uint8_t pin, bool high) { GPIO_Write(pin, high); }
#endif

/* At power-on, before any app: whatever ran before, PC6 is an input with no pulls and no digital input, so it can
 * never drive against the radio chip's audio. app.c's APP_Init calls this; it is here with the pin broker so the host
 * test can execute the same production function. */
void IO_BootGuard(void)
{
	pin_apply_input(PIN_WIRE);
}

static void perf_back(void)
{
#if APP_FM_ENABLE
	if (s_flags & F_FAST) {
		FMRX_ClockBack();
		SYSTEM_SetTicksPerSec(0);       /* the crystal's rate again */
	}
#endif
	s_flags &= (uint8_t)~F_FAST;
}

void IO_Open(const void *owner)
{
	perf_back();                      /* an app opened over another: the clock is the system's again */
	if (s_flags & F_STREAM)
		IO_AnalogStop();
	s_owner = owner;
	s_flags = F_OPEN | F_FG;
}

/* Programming, an update or the remote's picture has the radio: the app's pin, its stream and any fast clock go at
 * once (app.c calls this where SERIAL_LinkTaken is called). The app stays open and may claim again afterwards. */
void IO_LinkTaken(void)
{
	if (!(s_flags & F_OPEN))
		return;
	IO_AnalogStop();
	s_flags &= (uint8_t)~(F_CLAIM | F_OUT | F_HIGH);
	perf_back();
	pin_apply(PIN_WIRE, IO_MODE_IN);
}

void IO_Reset(const void *owner)
{
	if (!(s_flags & F_OPEN) || owner != s_owner)
		return;                       /* not the app it is open for: another app's pins stay as they are */
	IO_AnalogStop();
	pin_apply(IO_ALLOWED, IO_MODE_IN);   /* whatever ran before, PC6 is an input again (IO_BootGuard's state) */
	perf_back();                      /* the clock is the system's again */
	s_flags = 0;
}

void IO_Foreground(bool fg)
{
	if (fg)
		s_flags |= F_FG;
	else
		s_flags &= (uint8_t)~F_FG;    /* whose tick it is: not the claims' (those are the owner's, IO_Reset) */
}

bool IO_Claim(uint8_t pin, uint8_t mode)
{
	if (!(s_flags & F_OPEN) || !(s_flags & F_FG) || pin != IO_ALLOWED || (s_flags & F_CLAIM) || mode > IO_MODE_OUT_HI)
		return false;                 /* no app of ours, the pin is not free, or it is taken */
	if (mode != IO_MODE_IN && WIRE_On())
		return false;                 /* the wire has PC6 (ours, FM's or another app's): it cannot be driven */
	s_flags |= F_CLAIM;
	if (mode == IO_MODE_IN)
		s_flags &= (uint8_t)~(F_OUT | F_HIGH);
	else {
		s_flags |= F_OUT;
		if (mode == IO_MODE_OUT_HI)
			s_flags |= F_HIGH;
		else
			s_flags &= (uint8_t)~F_HIGH;
	}
	pin_apply(pin, mode);
	return true;
}

bool IO_Read(uint8_t pin)
{
	if (!(s_flags & F_OPEN) || !(s_flags & F_FG) || !(s_flags & F_CLAIM) || pin != IO_ALLOWED)
		return false;
	return pin_level(pin);
}

bool IO_Write(uint8_t pin, bool high)
{
	if (!(s_flags & F_OPEN) || !(s_flags & F_FG) || !(s_flags & F_CLAIM) || pin != IO_ALLOWED || !(s_flags & F_OUT))
		return false;
	if (high)
		s_flags |= F_HIGH;
	else
		s_flags &= (uint8_t)~F_HIGH;
	pin_drive(pin, high);
	return true;
}

void IO_Release(uint8_t pin)
{
	if (!(s_flags & F_OPEN) || !(s_flags & F_FG) || pin != IO_ALLOWED)
		return;
	s_flags &= (uint8_t)~(F_CLAIM | F_OUT | F_HIGH);
	if (!(s_flags & F_STREAM))
		pin_apply(pin, IO_MODE_IN);
}

/* In the interrupt: the wire's block of 32 samples into the app's ring, wrapping. The ring is the app's, so its
 * length and write point are kept here and never asked of the app. */
static void tap(const int16_t *x, uint32_t n)
{
	int16_t *r = s_ring;
	uint32_t cap = s_cap;

	if (!r || !cap)
		return;
	for (uint32_t i = 0; i < n; i++) {
		r[s_w] = x[i];
		if (++s_w == cap)
			s_w = 0;
	}
	s_last = x[n - 1u];
}

bool IO_AnalogStream(uint8_t pin, uint16_t rate, int16_t *ring, uint32_t n)
{
	if (!(s_flags & F_OPEN) || !(s_flags & F_FG) || pin != IO_ALLOWED || rate != WIRE_RATE || !ring
	    || n < WIRE_BLOCK || n > 0xFFFFu)
		return false;                 /* only the wire, at its own rate, into a ring that holds a block */
	if ((s_flags & F_STREAM) || (s_flags & F_OUT) || (s_flags & F_FAST))
		return false;                 /* already sampling, the app drives the pin, or the clock is fast */
	s_ring = ring;
	s_cap = (uint16_t)n;
	s_w = 0;
	s_last = 0;
	if (!WIRE_StartRx(tap)) {
		s_ring = 0;
		s_cap = 0;
		return false;                 /* somebody else (FM, another app's WIRE) has it */
	}
	s_flags |= F_STREAM;
	return true;
}

int16_t IO_AnalogRead(uint8_t pin)
{
	if (!(s_flags & F_OPEN) || !(s_flags & F_FG) || !(s_flags & F_STREAM) || pin != IO_ALLOWED)
		return 0;
	return s_last;
}

void IO_AnalogStop(void)
{
	if (!(s_flags & F_STREAM))
		return;
	WIRE_Stop();
	s_flags &= (uint8_t)~F_STREAM;
	s_ring = 0;
	s_cap = 0;
	if ((s_flags & F_OPEN) && !(s_flags & F_CLAIM))
		pin_apply(IO_ALLOWED, IO_MODE_IN);   /* the wire left the pin an input; so it stays */
	if (s_flags & F_OPEN)
		s_flags &= (uint8_t)~F_STREAM;
}

bool IO_Conflicting(void)
{
	return (s_flags & (F_CLAIM | F_STREAM | F_FAST)) != 0;
}

bool PERF_Set(uint8_t level)
{
	if (!(s_flags & F_OPEN) || !(s_flags & F_FG) || level > 1u)
		return false;                 /* the clock is the open app's, and there are two levels */
	if (level == 0u) {
		perf_back();
		return true;
	}
#if PERF_FAST_MEASURED && APP_FM_ENABLE
	if (s_flags & F_FAST)
		return true;
	if (WIRE_On())
		return false;                 /* the wire's sample timing and fill maths belong to the normal clock */
	if (BT_IsConnected() || PROGRAM_Busy() || UPD_Busy())
		return false;                 /* the link, the cable or the update needs the clock it set up */
	FMRX_ClockFast();
	if (!FMRX_ClockIsFast())
		return false;                 /* clock_fast left the clock as it was: not a level this build can give */
	SYSTEM_SetTicksPerSec(2500000u);   /* 160 MHz / 64 (fmrx.c's clock_fast) */
	s_flags |= F_FAST;
	return true;
#else
	return false;                     /* no fast clock in this build */
#endif
}

uint8_t PERF_Level(void) { return (s_flags & F_FAST) ? 1u : 0u; }
