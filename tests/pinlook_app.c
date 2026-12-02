// PIN LOOK: whether three pins of the processor that stock leaves alone look unconnected (PA0, PA5, PC6; docs/RE-NOTES.md), from the
// PC over the cable. Inputs with the chip's own weak pulls only: no pin is ever an output, and all is put back. Commands ("!app ..."):
//   i          what it is
//   p PIN      PIN 0 (PA0), 5 (PA5) or 38 (PC6): "@p PIN before DIR DIE PU PD" as it was, then for each of float, pull-up, pull-down the
//              digital level (ones of 50), and, for PA5 and PC6, the converter (mean, lowest, highest of 1023)
//   c PIN      the pull-up let go: the converter's value at about 0, 1, 3, 10, 30 and 100 ms (PA5, PC6): what is hung on the pin holds it
//   a HISS     PC6 held in the middle by both pulls at once, about 0.35 s of the converter: mean, lowest, highest, mean step, then the same
//              of PA1 (the microphone's loudness, stock's VOX), a check. HISS 1: the receiver's noise on the speaker meanwhile
//   q          the result of a measurement started on the radio: MENU waits 5 s (take the cable out: with a plug in, the microphone and the
//              speaker are off), then 10 s of quiet, then 10 s of talking. For both: PC6 lowest, highest, mean step; PA1 highest
//   b          the battery's converter value, a check that reading works
// Not part of the firmware.
#define APP_VERSION "1.2"
#include "app/userapp.h"
#include "app/monitor.h"
#include "bsp/ac695n.h"
#include "driver/gpio.h"
#include "driver/system.h"

#define ADC_CON REG32(0x001E3100u)
#define ADC_RES REG32(0x001E3104u)
static uint32_t s_next, s_calls;
static uint8_t  s_row;
static struct { int lo, hi, step, n, pa1; } s_res[2];
static uint32_t s_start;                                  // 0: nothing measured or running
static bool     s_done;

static const char *num(const char *s, uint32_t *v)
{
	while (*s == ' ')
		s++;
	for (*v = 0; *s >= '0' && *s <= '9'; s++)
		*v = *v * 10u + (uint32_t)(*s - '0');
	return s;
}

static int adc(uint8_t ch)
{
	ADC_CON = 0xF04Eu | (uint32_t)(ch & 15u) << 8;
	ADC_CON |= 0x10u;
	ADC_CON |= 0x40u;
	for (uint32_t i = 0; !(ADC_CON & 0x80u); i++)
		if (i > 100000u)
			return -1;
	(void)ADC_RES;
	ADC_CON |= 0x40u;
	for (uint32_t i = 0; !(ADC_CON & 0x80u); i++)
		if (i > 100000u)
			return -1;
	return (int)(ADC_RES & 0x3FFu);
}

static int chan(uint32_t pin) { return pin == 5u ? 1 : pin == 38u ? 11 : -1; }

static void pull(GPIO_Port_t *p, uint32_t b, int up, int down, int digital)
{
	p->DIR |= b;
	if (up) p->PU |= b; else p->PU &= ~b;
	if (down) p->PD |= b; else p->PD &= ~b;
	if (digital) p->DIE |= b; else p->DIE &= ~b;
}

static void measure(unsigned w)                          // about 0.15 s
{
	GPIO_Port_t *q = GPIO_PIN_TO_PORT(38);
	uint32_t m = GPIO_PIN_TO_BIT(38), d = q->DIE & m, u = q->PU & m, n = q->PD & m;
	int last = -1;

	if (!(q->DIR & m))
		return;
	pull(q, m, 1, 1, 0);
	SYSTEM_DelayMs(10);
	for (unsigned k = 0; k < 2u; k++) {
		ADC_CON = 0xF04Eu | (k ? 0u : 11u) << 8;
		ADC_CON |= 0x10u;
		ADC_CON |= 0x40u;
		for (unsigned i = 0; i < (k ? 100u : 1200u); i++) {
			uint32_t g = 0;
			while (!(ADC_CON & 0x80u) && ++g < 100000u)
				;
			int v = (int)(ADC_RES & 0x3FFu);
			ADC_CON |= 0x40u;
			if (i < 2u)
				continue;
			if (k) {
				if (v > s_res[w].pa1)
					s_res[w].pa1 = v;
				continue;
			}
			if (v < s_res[w].lo) s_res[w].lo = v;
			if (v > s_res[w].hi) s_res[w].hi = v;
			s_res[w].step += last < 0 ? 0 : v > last ? v - last : last - v;
			last = v;
			s_res[w].n++;
		}
	}
	q->PU = (q->PU & ~m) | u;
	q->PD = (q->PD & ~m) | n;
	q->DIE = (q->DIE & ~m) | d;
	SYSTEM_WatchdogClear();
}

static bool command(const char *s)
{
	char b[120], *o;
	uint32_t pin, i, one;
	GPIO_Port_t *p;
	int ch, lo, hi, sum;

	s_calls++;
	switch (*s++) {
	case 'i':
		MON_Line("@pin 1");
		return true;
	case 'a': {
		static const uint8_t CH[2] = { 11, 0 };
		GPIO_Port_t *q = GPIO_PIN_TO_PORT(38);
		uint32_t m6 = GPIO_PIN_TO_BIT(38), d6 = q->DIE & m6, u6 = q->PU & m6, n6 = q->PD & m6, hiss;
		(void)num(s, &hiss);
		if (!(q->DIR & m6) || RADIO_State() == RADIO_TX)
			return false;
		if (hiss) {
			RADIO_ProbeBegin();
			RADIO_ProbeListen(gVfo.freq);
		}
		pull(q, m6, 1, 1, 0);
		SYSTEM_DelayMs(200);
		for (unsigned k = 0; k < 2u; k++) {
			int last = -1, step = 0, n = 0;
			lo = 1023; hi = 0; sum = 0;
			ADC_CON = 0xF04Eu | (uint32_t)CH[k] << 8;
			ADC_CON |= 0x10u;
			ADC_CON |= 0x40u;
			for (i = 0; i < 3500u; i++) {
				uint32_t g = 0;
				while (!(ADC_CON & 0x80u) && ++g < 100000u)
					;
				int v = (int)(ADC_RES & 0x3FFu);
				ADC_CON |= 0x40u;
				if (i < 2u)
					continue;
				if (v < lo) lo = v;
				if (v > hi) hi = v;
				sum += v;
				step += last < 0 ? 0 : v > last ? v - last : last - v;
				last = v;
				n++;
			}
			SYSTEM_WatchdogClear();
			o = Put(b, k ? "@a PA1 mean " : "@a PC6 mean ");
			o = PutInt(o, sum / n);
			o = PutInt(Put(o, " lo "), lo);
			o = PutInt(Put(o, " hi "), hi);
			PutInt(Put(o, " step/100 "), step * 100 / n);
			MON_Line(b);
		}
		q->PU = (q->PU & ~m6) | u6;
		q->PD = (q->PD & ~m6) | n6;
		q->DIE = (q->DIE & ~m6) | d6;
		if (hiss)
			RADIO_ProbeEnd();
		return true;
	}
	case 'q':
		for (unsigned k = 0; k < 2u; k++) {
			o = Put(b, k ? "@q talk PC6 lo " : "@q quiet PC6 lo ");
			o = PutInt(o, s_res[k].lo);
			o = PutInt(Put(o, " hi "), s_res[k].hi);
			o = PutInt(Put(o, " step/100 "), s_res[k].n ? s_res[k].step * 100 / s_res[k].n : 0);
			o = PutInt(Put(o, " n "), s_res[k].n);
			PutInt(Put(o, " PA1 hi "), s_res[k].pa1);
			MON_Line(b);
		}
		MON_Line(s_done ? "@q done" : "@q not finished");
		return true;
	case 'b':
		PutInt(Put(b, "@b "), adc(6));
		MON_Line(b);
		return true;
	case 'p':
	case 'c': {
		bool decay = s[-1] == 'c';
		(void)num(s, &pin);
		if (pin != 0u && pin != 5u && pin != 38u)
			return false;
		ch = chan(pin);
		if (decay && ch < 0)
			return false;
		p = GPIO_PIN_TO_PORT((uint8_t)pin);
		uint32_t m = GPIO_PIN_TO_BIT((uint8_t)pin);
		uint32_t dir = p->DIR & m, die = p->DIE & m, pu = p->PU & m, pd = p->PD & m;
		o = PutInt(Put(b, decay ? "@c " : "@p "), (int)pin);
		o = PutInt(Put(o, " was "), (dir != 0) * 1 + 0);
		o = PutInt(Put(o, "/"), die != 0);
		o = PutInt(Put(o, "/"), pu != 0);
		PutInt(Put(o, "/"), pd != 0);
		MON_Line(b);
		if (!dir) {                                           // an output: nothing of ours to touch
			MON_Line("@p is an output, left alone");
			return true;
		}
		if (decay) {
			static const uint8_t AT[] = { 0, 1, 2, 7, 20, 70 };
			pull(p, m, 1, 0, 0);
			SYSTEM_DelayMs(20);
			pull(p, m, 0, 0, 0);
			o = Put(b, "@c");
			for (i = 0; i < sizeof AT; i++) {
				if (AT[i])
					SYSTEM_DelayMs(AT[i]);
				*o++ = ' ';
				o = PutInt(o, adc((uint8_t)ch));
			}
			MON_Line(b);
		} else
			for (unsigned k = 0; k < 3u; k++) {
				pull(p, m, k == 1u, k == 2u, 1);
				SYSTEM_DelayMs(10);
				for (one = i = 0; i < 50u; i++)
					one += (p->IN & m) != 0;
				o = Put(b, k == 0u ? "@p float " : k == 1u ? "@p up " : "@p down ");
				o = PutInt(o, (int)one);
				if (ch >= 0) {
					pull(p, m, k == 1u, k == 2u, 0);
					SYSTEM_DelayMs(10);
					lo = 1023; hi = 0; sum = 0;
					for (i = 0; i < 32u; i++) {
						int v = adc((uint8_t)ch);
						sum += v;
						if (v < lo) lo = v;
						if (v > hi) hi = v;
					}
					o = PutInt(Put(o, " adc "), sum / 32);
					o = PutInt(Put(o, " "), lo);
					o = PutInt(Put(o, " "), hi);
				}
				MON_Line(b);
			}
		p->PU = (p->PU & ~m) | pu;
		p->PD = (p->PD & ~m) | pd;
		p->DIE = (p->DIE & ~m) | die;
		return true;
	}
	}
	return false;
}

static void enter(void)
{
	APP_HoldSaves(true);
	gMonApp = command;
}

static void leave(void)
{
	gMonApp = 0;
	APP_HoldSaves(false);
}

static AppsResult_t key(KEY_Code_t k)
{
	if (k == KEY_ACT_EXIT)
		return APPS_EXIT;
	if (k == KEY_ACT_MENU) {
		for (unsigned i = 0; i < 2u; i++) {
			s_res[i].lo = 1023;
			s_res[i].hi = s_res[i].step = s_res[i].n = s_res[i].pa1 = 0;
		}
		s_done = false;
		s_start = gAppsUptimeMs ? gAppsUptimeMs : 1u;
		s_next = 0;
	}
	return APPS_STAY;
}

static void row(uint8_t r)
{
	char b[40];

	b[0] = 0;
	uint32_t t = s_start ? gAppsUptimeMs - s_start : 0;
	if (r == 0)
		Put(b, !s_start ? "MENU: START" : s_done ? "DONE, PLUG IN" : t < 5000u ? "TAKE THE CABLE OUT" : t < 15000u ? "BE QUIET" : "TALK INTO IT NOW");
	else if (r == 2)
		PutInt(Put(b, "SECONDS "), (int)(t / 1000u));
	else if (r == 3)
		PutInt(Put(b, "QUIET PC6 "), s_res[0].hi ? s_res[0].hi - s_res[0].lo : 0);
	else if (r == 4)
		PutInt(Put(b, "TALK PC6 "), s_res[1].hi ? s_res[1].hi - s_res[1].lo : 0);
	else if (r == 6)
		PutInt(Put(b, "PA1 QUIET "), s_res[0].pa1);
	else if (r == 7)
		PutInt(Put(b, "PA1 TALK "), s_res[1].pa1);
	else if (r == 9)
		Put(b, "EXIT LEAVES");
	Print(r, b, r == 0 ? COLOR_ACCENT : COLOR_DIM);
}

static AppsResult_t tick(bool full)
{
	if (full) {
		Clear("PIN LOOK", "");
		s_row = 0;
		s_next = 0;
	}
	if (s_start && !s_done) {
		uint32_t t = gAppsUptimeMs - s_start;
		if (t >= 25000u)
			s_done = true;
		else if (t >= 5000u)
			measure(t < 15000u ? 0 : 1);
	}
	if (s_row < 10)
		row(s_row++);
	else if (gAppsUptimeMs >= s_next) {
		s_next = gAppsUptimeMs + 500u;
		s_row = 0;
	}
	return APPS_STAY;
}

USER_APP_RX("PIN LOOK", enter, key, tick, leave, "MENU  MEASURE\nCABLE OUT, QUIET,\nTHEN TALK\nEXIT  LEAVE");
