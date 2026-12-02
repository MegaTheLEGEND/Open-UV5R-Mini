// P25 CPU: is the radio's processor fast enough for the four-level P25 receiver (UV-5R-Mini-Apps/p25fm/c4fm.c)? Samples recorded on
// a PC (an SDR, FM-demodulated, then the receiver's own first stage: 24 000 a second) come over the cable, are kept, then decoded
// here while the time is taken. Nothing is received or sent on the air. Built as one file with c4fm.h and c4fm.c in front of it
// (tests/p25cpu_make.py, the float unit on); the PC side is tests/p25cpu.py. Commands (radiomon `!app ...`):
//   i            @p25 room, the buffer's size
//   c            the first stage alone: 1 s of samples at 600 000 a second (as the FM receiver gives them), time in µs
//   d HEX        samples (int16, 4 hex digits each, low byte first) into the buffer
//   r            decode the buffer, time in µs; then the totals so far
//   z            all from the start
#define APP_VERSION "1.0"
#include "app/userapp.h"
#include "app/monitor.h"
#include "driver/system.h"

void *malloc(size_t n);
void free(void *p);

static uint32_t s_cap;                  // samples the buffer holds: as many as the heap gives, 8192 at most

static int16_t *s_buf;
static uint32_t s_n, s_done, s_us, s_feed_us, s_t, s_ops[8];
static void    *s_rx;

void C4FM_Tsbk(const uint8_t *m) { s_ops[s_t++ & 7u] = (uint32_t)(m[0] & 0x3Fu) << 8 | m[1]; }
void C4FM_Voice(const uint8_t *b) { (void)b; }
void C4FM_Lc(const uint8_t *lc) { (void)lc; }
void C4FM_Es(const uint8_t *es) { (void)es; }

static void feed24(const int16_t *v, uint32_t n)       // into the ring as C4FM_Feed would put them
{
	Rx_t *p = s;

	for (uint32_t i = 0; i < n; i++)
		p->ring[p->in++ & (RING - 1u)] = v[i];
}

static uint32_t us(uint32_t raw) { return (uint32_t)((uint64_t)raw * 1000000u / SYSTEM_TicksPerSec()); }

static int hexd(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; }

static void totals(void)
{
	char b[130], *o;

	o = PutInt(Put(b, "@p25 samples "), (int)s_done);
	o = PutInt(Put(o, " us "), (int)s_us);
	o = PutInt(Put(o, " syncs "), (int)gC4fm.syncs);
	o = PutInt(Put(o, " nids "), (int)gC4fm.nids);
	o = PutInt(Put(o, " bad "), (int)gC4fm.nid_bad);
	o = PutInt(Put(o, " nac "), gC4fm.nac);
	o = PutInt(Put(o, " tsbk "), (int)gC4fm.tsbk_ok);
	o = PutInt(Put(o, " tsbkbad "), (int)gC4fm.tsbk_bad);
	o = PutInt(Put(o, " lost "), (int)gC4fm.lost);
	o = Put(o, " ops");
	for (uint32_t i = 0; i < 8u && i < s_t; i++)
		o = PutInt(Put(o, " "), (int)s_ops[(s_t - 1u - i) & 7u]);
	MON_Line(b);
}

static bool command(const char *s0)
{
	char b[80];
	const char *p = s0 + 1;

	switch (*s0) {
	case 'i':
		PutInt(Put(PutInt(Put(b, "@p25 room "), s_rx ? (int)C4FM_ROOM : 0), " buf "), s_buf ? (int)s_cap : 0);
		MON_Line(b);
		return true;
	case 'z':
		C4FM_Reset(s_rx);
		s_n = s_done = s_us = s_t = 0;
		MON_Line("@p25 fresh");
		return true;
	case 'c': {
		int32_t *x = (int32_t *)s_buf;            // the buffer, free for the moment
		uint32_t t, sum = 0;
		if (!x)
			return false;
		for (uint32_t i = 0; i < 500u; i++)
			x[i] = (int32_t)((i * 37u) % 2400u) - 1200;
		C4FM_Reset(s_rx);
		t = SYSTEM_Raw();
		for (uint32_t k = 0; k < 1200u; k++) {          // 600 000
			C4FM_Feed(x, 500);
			s->out = s->in;                             // nothing behind it
			if ((k & 15u) == 15u) {
				uint32_t u = SYSTEM_Raw();
				sum += u - t;
				t = u;
				SYSTEM_WatchdogClear();
			}
		}
		s_feed_us = us(sum + (SYSTEM_Raw() - t));
		C4FM_Reset(s_rx);
		s_n = s_done = s_us = s_t = 0;
		PutInt(Put(b, "@p25 feed 600000 samples us "), (int)s_feed_us);
		MON_Line(b);
		return true;
	}
	case 'd':
		if (!s_buf)
			return false;
		while (*p == ' ')
			p++;
		for (;;) {
			int a = hexd(p[0]), b1 = a < 0 ? -1 : hexd(p[1]), c = b1 < 0 ? -1 : hexd(p[2]), d = c < 0 ? -1 : hexd(p[3]);
			if (d < 0 || s_n >= s_cap)
				break;
			s_buf[s_n++] = (int16_t)(uint16_t)(c << 12 | d << 8 | a << 4 | b1);
			p += 4;
		}
		PutInt(Put(b, "@d "), (int)s_n);
		MON_Line(b);
		return true;
	case 'r': {
		uint32_t t = SYSTEM_Raw(), sum = 0;
		for (uint32_t i = 0; i < s_n; i += 256u) {
			feed24(s_buf + i, s_n - i < 256u ? s_n - i : 256u);
			C4FM_Poll();
			uint32_t u = SYSTEM_Raw();
			sum += u - t;
			t = u;
			SYSTEM_WatchdogClear();
		}
		s_us += us(sum);
		s_done += s_n;
		s_n = 0;
		totals();
		return true;
	}
	}
	return false;
}

static void enter(void)
{
	APP_HoldSaves(true);
	s_rx = malloc(C4FM_ROOM);
	for (s_cap = 8192u; s_cap >= 1024u && !(s_buf = malloc(s_cap * 2u)); s_cap /= 2u)
		;
	C4FM_Reset(s_rx);
	s_n = s_done = s_us = s_t = s_feed_us = 0;
	gMonApp = command;
}

static void leave(void)
{
	gMonApp = 0;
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
		Clear("P25 CPU", "TEST");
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
	case 2: PutInt(Put(b, "SAMPLES "), (int)s_done); break;
	case 3: PutInt(Put(b, "SYNCS "), (int)gC4fm.syncs); break;
	case 4: PutInt(Put(b, "NIDS OK "), (int)(gC4fm.nids - gC4fm.nid_bad)); break;
	case 5: PutInt(Put(b, "TSBK "), (int)gC4fm.tsbk_ok); break;
	case 6: PutInt(Put(b, "CPU % "), s_done ? (int)((uint64_t)s_us * 24000u / 10000u / s_done) : 0); break;
	case 7: PutInt(Put(b, "FEED % "), (int)(s_feed_us / 10000u)); break;
	case 9: Put(b, "EXIT LEAVES"); break;
	}
	Print(s_row, b, s_row < 7u ? COLOR_TEXT : COLOR_DIM);
	s_row++;
	return APPS_STAY;
}

USER_APP("P25 CPU", enter, key, tick, leave, "THE PC SENDS A\nRECORDING; THE\nRADIO DECODES IT\nAND TIMES IT\nEXIT  LEAVE");
