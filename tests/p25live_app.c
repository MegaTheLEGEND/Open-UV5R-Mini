// P25 LIVE: the receive-audio wire (the FD6818's audio to PC6, pin 34; docs/RE-NOTES.md) read by the processor's converter at a
// steady rate, handed to the PC, or given straight to the P25 receiver (UV-5R-Mini-Apps/p25fm/c4fm.c, its 24 000 samples a second).
// Receive only. Built as one file with the receiver in it: python tests/p25cpu_make.py tests/p25live_app.c. The PC side:
// tests/p25live.py. Commands (radiomon `!app ...`); while one runs the radio does nothing else:
//   f F          listen on F (10 Hz units) with the squelch held open and the receive filters off (REG_2B bits 10, 9, 8)
//   x            stop listening (the receiver as the radio had it)
//   t            how long one conversion takes
//   k WORD       the converter's control word (decimal; 61518 = 0xF04E, the one PIN LOOK uses)
//   c RATE       a block of samples at RATE a second into the buffer: the real rate, lowest, highest, mean
//   h K          the buffer's part K (28 samples, 3 hex digits each)
//   l SECONDS    (up to 40) the P25 receiver on the wire for that long (24 000 a second): frames, messages, samples missed
//   s            the totals
#define APP_VERSION "1.1"
#include "app/userapp.h"
#include "app/monitor.h"
#include "bsp/ac695n.h"
#include "driver/bk4819.h"
#include "driver/gpio.h"
#include "driver/system.h"

void *malloc(size_t n);
void free(void *p);

#define ADC_CON REG32(0x001E3100u)
#define ADC_RES REG32(0x001E3104u)
#define PC6     38u
#define PER_LINE 28u

static int16_t *s_buf;
static void    *s_rx;
static uint32_t s_cap, s_n, s_miss, s_t, s_ops[4], s_freq;
static uint16_t s_keep2b;
static bool     s_on;
static uint32_t s_con = 0x004Au;                       // the converter's control word: bits 12-15 a wait, 0-2 the clock divider

void C4FM_Tsbk(const uint8_t *m) { s_ops[s_t++ & 3u] = (uint32_t)(m[0] & 0x3Fu) << 8 | m[1]; }
void C4FM_Voice(const uint8_t *b) { (void)b; }
void C4FM_Lc(const uint8_t *lc) { (void)lc; }
void C4FM_Es(const uint8_t *es) { (void)es; }

static void feed24(const int16_t *v, uint32_t n)       // into the receiver's ring, after its first stage
{
	Rx_t *p = s;

	for (uint32_t i = 0; i < n; i++)
		p->ring[p->in++ & (RING - 1u)] = v[i];
}

static const char *num(const char *s, uint32_t *v)
{
	while (*s == ' ')
		s++;
	for (*v = 0; *s >= '0' && *s <= '9'; s++)
		*v = *v * 10u + (uint32_t)(*s - '0');
	return s;
}

static void adc_on(void)                               // PC6: an input, no pulls, not digital; the converter on its channel 11
{
	GPIO_Port_t *q = GPIO_PIN_TO_PORT(PC6);
	uint32_t m = GPIO_PIN_TO_BIT(PC6);

	q->DIR |= m;
	q->PU &= ~m;
	q->PD &= ~m;
	q->DIE &= ~m;
	ADC_CON = (s_con & ~0x0F00u) | 11u << 8;
	ADC_CON |= 0x10u;
}

static int adc(void)                                   // one conversion, started now
{
	uint32_t g = 0;

	ADC_CON |= 0x40u;
	while (!(ADC_CON & 0x80u) && ++g < 100000u)
		;
	return (int)(ADC_RES & 0x3FFu);
}

static uint32_t ticks_us(uint32_t t) { return (uint32_t)((uint64_t)t * 1000000u / SYSTEM_TicksPerSec()); }

static void listen(uint32_t f)
{
	if (!s_on) {
		RADIO_ProbeBegin();
		s_keep2b = BK4819_ReadRegister(0x2B);
	}
	s_on = true;
	s_freq = f;
	RADIO_ProbeListen(f);
	BK4819_WriteRegister(0x2B, (uint16_t)(s_keep2b | 0x0700u));
}

static void quiet(void)
{
	if (!s_on)
		return;
	BK4819_WriteRegister(0x2B, s_keep2b);
	RADIO_ProbeEnd();
	s_on = false;
}

static void totals(void)
{
	char b[130], *o;

	o = PutInt(Put(b, "@l syncs "), (int)gC4fm.syncs);
	o = PutInt(Put(o, " nids "), (int)gC4fm.nids);
	o = PutInt(Put(o, " bad "), (int)gC4fm.nid_bad);
	o = PutInt(Put(o, " nac "), gC4fm.nac);
	o = PutInt(Put(o, " tsbk "), (int)gC4fm.tsbk_ok);
	o = PutInt(Put(o, " tsbkbad "), (int)gC4fm.tsbk_bad);
	o = PutInt(Put(o, " ldus "), (int)gC4fm.ldus);
	o = PutInt(Put(o, " missed "), (int)s_miss);
	o = PutInt(Put(o, " dev "), (int)gC4fm.dev);
	o = Put(o, " ops");
	for (uint32_t i = 0; i < 4u && i < s_t; i++)
		o = PutInt(Put(o, " "), (int)s_ops[(s_t - 1u - i) & 3u]);
	MON_Line(b);
}

static bool command(const char *s0)
{
	char b[130], *o;
	const char *p = s0 + 1;
	uint32_t v, t0, step, next, i;

	if (!s_buf || !s_rx)
		return false;
	switch (*s0) {
	case 'f':
		num(p, &v);
		if (v < 1800000u || v > 130000000u)
			return false;
		listen(v);
		PutInt(Put(b, "@f "), (int)v);
		MON_Line(b);
		return true;
	case 'x':
		quiet();
		MON_Line("@x");
		return true;
	case 'k':
		num(p, &v);
		s_con = v & 0xF0FFu;
		PutInt(Put(b, "@k "), (int)s_con);
		MON_Line(b);
		return true;
	case 't':
		adc_on();
		t0 = SYSTEM_Raw();
		for (i = 0; i < 2000u; i++)
			(void)adc();
		PutInt(Put(b, "@t us per 1000 conversions "), (int)(ticks_us(SYSTEM_Raw() - t0) / 2u));
		MON_Line(b);
		return true;
	case 'c': {
		int lo = 1023, hi = 0, sum = 0;
		num(p, &v);
		if (v < 1000u || v > 100000u)
			return false;
		adc_on();
		step = (uint32_t)(((uint64_t)SYSTEM_TicksPerSec() << 8) / v);   // in 1/256 ticks
		t0 = SYSTEM_Raw();
		next = 0;
		for (i = 0; i < s_cap; i++) {
			next += step;
			while ((SYSTEM_Raw() - t0) << 8 < next)
				;
			int a = adc();
			s_buf[i] = (int16_t)a;
			if (a < lo) lo = a;
			if (a > hi) hi = a;
			sum += a;
			if ((i & 255u) == 255u)
				SYSTEM_WatchdogClear();
		}
		v = ticks_us(SYSTEM_Raw() - t0);
		o = PutInt(Put(b, "@c n "), (int)s_cap);
		o = PutInt(Put(o, " us "), (int)v);
		o = PutInt(Put(o, " lo "), lo);
		o = PutInt(Put(o, " hi "), hi);
		PutInt(Put(o, " mean "), sum / (int)s_cap);
		MON_Line(b);
		return true;
	}
	case 'h': {
		static const char H[] = "0123456789ABCDEF";
		num(p, &v);
		if (v * PER_LINE >= s_cap)
			return false;
		o = PutInt(Put(b, "@h "), (int)v);
		*o++ = ' ';
		for (i = v * PER_LINE; i < (v + 1u) * PER_LINE && i < s_cap; i++) {
			uint16_t a = (uint16_t)s_buf[i];
			*o++ = H[a >> 8 & 15u];
			*o++ = H[a >> 4 & 15u];
			*o++ = H[a & 15u];
		}
		*o = 0;
		MON_Line(b);
		return true;
	}
	case 'l': {
		uint32_t total, k = 0, late;
		int16_t blk[32];
		num(p, &v);
		if (v < 1u || v > 40u)
			return false;
		adc_on();
		C4FM_Reset(s_rx);
		s_miss = s_t = 0;
		step = (uint32_t)(((uint64_t)SYSTEM_TicksPerSec() << 8) / 24000u);
		total = v * 24000u;
		t0 = SYSTEM_Raw();
		next = 0;
		for (i = 0; i < total; i++) {
			next += step;
			late = ((SYSTEM_Raw() - t0) << 8);
			if (late > next + 2u * step) {                 // more than two samples behind: those are lost
				uint32_t lost = (late - next) / step;
				s_miss += lost;
				next += lost * step;
				i += lost;
			}
			while ((SYSTEM_Raw() - t0) << 8 < next)
				;
			blk[k++] = (int16_t)((adc() - 512) * 16);
			if (k == 32u) {
				feed24(blk, 32);
				C4FM_Poll();
				k = 0;
				SYSTEM_WatchdogClear();
			}
		}
		totals();
		return true;
	}
	case 's':
		totals();
		return true;
	}
	return false;
}

static void enter(void)
{
	APP_HoldSaves(true);
	APP_OwnSide();
	s_rx = malloc(C4FM_ROOM);
	for (s_cap = 2048u; s_cap >= 256u && !(s_buf = malloc(s_cap * 2u)); s_cap /= 2u)
		;
	C4FM_Reset(s_rx);
	s_on = false;
	gMonApp = command;
}

static void leave(void)
{
	gMonApp = 0;
	quiet();
	C4FM_Reset(0);
	free(s_buf);
	free(s_rx);
	s_buf = 0;
	s_rx = 0;
	APP_HoldSaves(false);
}

static AppsResult_t key(KEY_Code_t k) { return k == KEY_ACT_EXIT ? APPS_EXIT : APPS_STAY; }

static uint8_t  s_row;
static uint32_t s_next;

static AppsResult_t tick(bool full)
{
	char b[40];

	if (full) {
		Clear("P25 LIVE", "RX ONLY");
		s_row = 0;
	}
	if (s_row >= 10u) {
		if (gAppsUptimeMs < s_next)
			return APPS_STAY;
		s_next = gAppsUptimeMs + 500u;
		s_row = 0;
	}
	b[0] = 0;
	switch (s_row) {
	case 0: Put(b, !s_rx || !s_buf ? "NO ROOM" : "THE PC DRIVES THIS"); break;
	case 2: PutInt(Put(b, "KHZ "), s_on ? (int)(s_freq / 100u) : 0); break;
	case 3: PutInt(Put(b, "SYNCS "), (int)gC4fm.syncs); break;
	case 4: PutInt(Put(b, "NIDS OK "), (int)(gC4fm.nids - gC4fm.nid_bad)); break;
	case 5: PutInt(Put(b, "TSBK "), (int)gC4fm.tsbk_ok); break;
	case 6: PutInt(Put(b, "MISSED "), (int)s_miss); break;
	case 9: Put(b, "EXIT LEAVES"); break;
	}
	Print(s_row, b, s_row < 7u ? COLOR_TEXT : COLOR_DIM);
	s_row++;
	return APPS_STAY;
}

USER_APP_RX("P25 LIVE", enter, key, tick, leave, "THE WIRE TO PC6\nREAD AND DECODED\nTHE PC DRIVES IT\nEXIT  LEAVE");
