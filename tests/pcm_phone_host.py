#!/usr/bin/env python3
"""An app's decoded voice with the internal RX AUDIO input (src/platform/jl_sdk/fmrx.c, FMRX_Pcm*): the DAC is taken, so with Listen on it goes to
the phone alone, at 8000 samples a second by the clock, none lost and none twice; with Listen off there is no sound.   python tests/pcm_phone_host.py"""
import os, re, subprocess, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); OUT = os.path.join(ROOT, 'build', 'pcm-phone'); os.makedirs(OUT, exist_ok=True)
s = open(os.path.join(ROOT, 'src/platform/jl_sdk/fmrx.c'), encoding='utf8').read().replace('\r\n', '\n')
def cut(a, b): i = s.index(a); return s[i:s.index(b, i) + len(b)]
code = cut('#define PCM_LEN', '\n') + cut('static int16_t           s_pcm[PCM_LEN];', '\n') + cut('static volatile uint32_t s_pin, s_pout;', '\n') + cut('static bool              s_pcm_phone;', 'IRQ_Restore(irq);\n\treturn n;\n}\n')
code2 = cut('bool FMRX_PcmStart(void)', '\n}\n') + cut('static void pcm_mirror(', '\n}\n') + cut('uint32_t FMRX_PcmPut(', '\n}\n') + cut('uint32_t FMRX_PcmQueued', '\n') + cut('void FMRX_PcmStop(void)', '\n}\n')
open(os.path.join(OUT, 't.c'), 'w').write('''#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
typedef void (*FmrxMirror_t)(uint8_t src, const int16_t *x, uint32_t n); enum { FMRX_MIRROR_FM, FMRX_MIRROR_BEEP }; static FmrxMirror_t s_mirror;
enum { FMRX_MIRROR_PCM = 2 }; static struct { uint8_t spare[4]; } gBtRaw = { { 1, 1 } };
static uint32_t nmir; static int32_t mlast; static bool mjump;
static void mir(uint8_t src, const int16_t *x, uint32_t n) { assert(src == FMRX_MIRROR_PCM); while (n--) { if (*x - mlast > 10 || mlast - *x > 10) mjump = true; mlast = *x++; nmir++; } }
static uint32_t now, s_rx_drive, s_bleft; static bool listen_, s_open, s_beep = true, s_pumping; enum { PCM_PUT = 1, PCM_SOURCE }; static uint8_t s_pcm_on; static int16_t s_pprev; static void (*gWireAfter)(void);
static uint32_t SYSTEM_Ms(void) { return now; } static uint32_t IRQ_Save(void) { return 0; } static void IRQ_Restore(uint32_t i) { (void)i; } static bool AUDIO_On(void) { return listen_; }
static int16_t got[1 << 16]; static uint32_t ngot;
static void AUDIO_Pcm8k(const int16_t *x, uint32_t n) { while (n--) got[ngot++] = *x++; }
enum { AUDIO_PCM }; static bool amp; static void IO_Amp(int w, bool on) { (void)w; amp = on; }
static bool FMRX_BeepPrepare(void) { return !s_rx_drive; } static void FMRX_PcmPump(void) {}
''' + code + code2 + '''
int main(void) {
	int16_t x[160]; uint32_t sent = 0, i = 0;
	s_rx_drive = 1;
	assert(!FMRX_PcmStart() && !FMRX_PcmPut(x, 160));             /* Listen off: no sound */
	listen_ = true; now = 1000;
	assert(FMRX_PcmStart() && !amp && !s_pcm_on);                  /* the speaker's amplifier stays off */
	for (int t = 0; t < 2000; t++, now++) {                        /* 2 s; an app that keeps the queue full */
		uint32_t n, k;
		for (n = 0; n < 160; n++) x[n] = (int16_t)(i + n);
		k = FMRX_PcmPut(x, 160); i += k; sent += k;
		assert(FMRX_PcmQueued() <= PCM_LEN);
	}
	assert(sent == ngot && sent >= 16000 && sent <= 16000 + PCM_LEN);   /* 8000 a second, and what is queued */
	for (uint32_t k = 0; k < ngot; k++) assert(got[k] == (int16_t)k);
	now += 64; assert(!FMRX_PcmQueued());                          /* it runs empty as a speaker would */
	now += 100000; assert(!FMRX_PcmQueued() && FMRX_PcmPut(x, 160) == 160 && FMRX_PcmQueued() == 160);
	FMRX_PcmStop(); assert(!FMRX_PcmQueued() && !FMRX_PcmPut(x, 160));
	listen_ = false; s_mirror = mir; now += 100;                   /* no phone, a Bluetooth speaker (AUDIO LINK): 8000 a second */
	assert(FMRX_PcmStart() && !s_pcm_on);
	for (uint32_t t0 = now, v = 0; now - t0 < 1000; now++) {
		uint32_t k;
		for (uint32_t n = 0; n < 160; n++) x[n] = (int16_t)(((v + n) % 200u) * 10u < 1000u ? ((v + n) % 200u) * 10u : 2000u - ((v + n) % 200u) * 10u);
		k = FMRX_PcmPut(x, 160); v += k;
		assert(FMRX_PcmQueued() <= PCM_LEN);
	}
	assert(nmir >= 8000 && nmir <= 8000 + PCM_LEN && !mjump);
	FMRX_PcmStop(); nmir = 0; gBtRaw.spare[1] = 0; assert(FMRX_PcmStart() && FMRX_PcmPut(x, 100) == 100 && !nmir); gBtRaw.spare[1] = 1;   /* an app that does not say it takes voice gets none */
	FMRX_PcmStop(); s_mirror = 0; listen_ = true;
	s_rx_drive = 0; assert(FMRX_PcmStart() && s_pcm_on && amp && !s_pcm_phone);   /* the wire: the speaker, and the phone too */
	ngot = 0; assert(FMRX_PcmPut(x, 160) == 160 && ngot == 160 && FMRX_PcmQueued() == 160);
	FMRX_PcmStop(); assert(!s_pcm_on && !amp);
	puts("pcm_phone_host: all passed"); return 0;
}
''')
exe = os.path.join(OUT, 't.exe'); env = dict(os.environ)
if os.name == 'nt' and os.path.isdir('C:/msys64/mingw64/bin'): env['PATH'] = 'C:/msys64/mingw64/bin;' + env['PATH']
subprocess.run(['gcc', '-std=c11', '-Wall', '-Wextra', '-Wno-unused-parameter', '-Wno-unused-variable', '-Wno-unused-but-set-variable', '-o', exe, os.path.join(OUT, 't.c')], check=True, env=env)
sys.exit(subprocess.run([exe], env=env).returncode)
