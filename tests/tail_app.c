#define APP_VERSION "0.1"
#include "app/userapp.h"
#include "app/monitor.h"
#include "driver/bk4819.h"
#include "radio/radio.h"
// TAIL TEST: how long the chip's squelch takes to close when a station goes, receive only. Parked on a steady station, the
// synthesiser is moved to an empty channel in one step; the squelch bit, RSSI, noise and glitch are read every 2 ms.
//   !app t F1 F2 [REG_4E]   F in 10 Hz units
static void wr(uint8_t r, uint16_t v) { BK4819_WriteRegister(r, v); }
static uint16_t rd(uint8_t r) { return BK4819_ReadRegister(r); }
static const char *num(const char *a, uint32_t *v) { *v = 0; while (*a == ' ') a++; while (*a >= '0' && *a <= '9') *v = *v * 10u + (uint32_t)(*a++ - '0'); return a; }
#define N 160
static uint8_t s_r[N], s_n[N], s_g[N], s_q[N / 8];
static void jump(uint32_t f)
{
	uint16_t r30 = rd(0x30);
	wr(0x38, (uint16_t)f); wr(0x39, (uint16_t)(f >> 16));
	wr(0x30, (uint16_t)(r30 & ~0x8000u)); wr(0x30, r30);
}
static bool command(const char *a)
{
	uint32_t f1, f2, e;
	char b[132], *o;
	if (*a != 't') return false;
	num(num(num(a + 1, &f1), &f2), &e);
	if (f1 < 1800000u || f2 < 1800000u) return false;
	uint32_t keep = gVfo.freq;
	gVfo.freq = f1; RADIO_Apply(); gVfo.freq = keep;     // the system's thresholds for that channel
	uint16_t thr = rd(0x78), k4e = rd(0x4E), k4f = rd(0x4F), k4d = rd(0x4D);
	RADIO_ProbeBegin(); RADIO_ProbeListen(f1);
	uint16_t af = rd(0x47); RADIO_ProbeListen(0); wr(0x47, (uint16_t)(af & ~0x0F00u));
	wr(0x78, thr); if (e) wr(0x4E, (uint16_t)e);
	SYSTEM_DelayMs(800);
	uint16_t sq0 = rd(0x0C) & 2u;
	int r0 = (rd(0x67) & 0x1FF) / 2 - 160, n0 = rd(0x65) & 0x7F, g0 = rd(0x63) & 0xFF;
	for (unsigned i = 0; i < sizeof s_q; i++) s_q[i] = 0;
	jump(f2);
	uint32_t last = 0;
	for (unsigned i = 0; i < N; i++) {
		if (rd(0x0C) & 2u) { s_q[i / 8u] |= (uint8_t)(1u << (i & 7u)); last = i + 1u; }
		s_r[i] = (uint8_t)((rd(0x67) & 0x1FFu) / 2u); s_n[i] = (uint8_t)(rd(0x65) & 0x7Fu); s_g[i] = (uint8_t)rd(0x63);
		SYSTEM_DelayMs(2);
	}
	wr(0x4E, k4e); RADIO_ProbeEnd();
	o = PutInt(Put(PutInt(Put(PutInt(Put(PutInt(Put(PutInt(Put(b, "@t thr "), thr), " 4E "), k4e), " 4F "), k4f), " 4D "), k4d), " open0 "), sq0);
	o = PutInt(Put(PutInt(Put(PutInt(Put(PutInt(Put(o, " rssi "), r0), " noise "), n0), " glitch "), g0), " lastopen_ms "), (int)last * 2);
	(void)o; MON_Line(b);
	for (int k = 0; k < 3; k++) {
		const uint8_t *v = k == 0 ? s_r : k == 1 ? s_n : s_g;
		o = Put(b, k == 0 ? "@r" : k == 1 ? "@n" : "@g");
		for (unsigned i = 0; i < N; i += i < 40 ? 4 : 10) o = PutInt(Put(o, " "), v[i]);
		MON_Line(b);
	}
	return true;
}
static void enter(void) { gMonApp = command; }
static void leave(void) { gMonApp = 0; }
static AppsResult_t key(KEY_Code_t k) { return k == KEY_ACT_EXIT ? APPS_EXIT : APPS_STAY; }
static AppsResult_t tick(bool full) { if (full) UI_PrintString("TAIL TEST", 2, 2, COLOR_TEXT, COLOR_BG, 1); return APPS_STAY; }
USER_APP("TAIL TEST", enter, key, tick, leave, "TIMES THE SQUELCH.\nRECEIVE ONLY.\nEXIT  LEAVE");
