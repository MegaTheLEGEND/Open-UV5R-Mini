#!/usr/bin/env python3
"""AUDIO LINK's mixer on the PC (rs_add, radio_block and the rings, taken out of UV-5R-Mini-Apps/audiolink/audiolink.c): a tone at the
receiver's input, a main loop that is late now and then, packets of 8 frames as stream() makes them. The sound must have no gaps.

    python tests/speaker_host.py       (skips without an apps checkout, UV5R_APPS)
"""
import os, re, subprocess, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
APP = os.path.join(os.environ.get('UV5R_APPS') or os.path.join(os.path.dirname(ROOT), 'UV-5R-Mini-Apps'), 'audiolink', 'audiolink.c')

HEAD = r'''
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#define WIRE_RATE 24000u
'''
WORLD = r'''
static struct { int16_t d_fm[FM_RING], d_beep[BEEP_RING]; SRing_t wire, fm, beep, voice; } s_w, *W = &s_w;
static bool s_wire_on;
'''
MAIN = r'''
int main(void)
{
	int bad = 0;
	W->wire.d = W->fm.d = W->d_fm; W->wire.size = W->fm.size = FM_RING; W->voice.d = W->d_fm; W->voice.size = FM_RING; W->beep.d = W->d_beep; W->beep.size = BEEP_RING;
	for (int what = 0; what < 3; what++) {   /* the receiver, the FM radio, an app's voice in the bunches of a P25 call */
		uint32_t in = 0, sent = 0, rate = what == 2 ? 8000u : what ? FM_RATE : WIRE_RATE;
		double t = 0, last = 0, prev = 0;
		unsigned gaps = 0, lost = 0, n = 0;
		SRing_t *q = what == 2 ? &W->voice : what ? &W->fm : &W->wire;
		srand(1); q->r = q->w = 0; rs_start(44100u);
		while (t < 30) {
			t += .001 + .005 * rand() / RAND_MAX + (rand() % 100 ? 0 : .012);    /* a pass of the main loop, one in 100 slow */
			while (in < (uint32_t)(t * rate) / 32u * 32u) {
				if ((uint16_t)(q->w - q->r) >= q->size) lost++;
				ring_put(q, (int16_t)(8000 * sin(2 * 3.14159265 * 400 * in / rate)));
				in++;
			}
			if (what == 2) t += .05 + .07 * rand() / RAND_MAX;           /* and its long turns of the main loop */
			while (what == 1 ? (uint16_t)(q->w - q->r) / (128u * FM_RATE / 44100u + 1u) >= 8u : (uint32_t)(t * 44100 / 128) >= sent + 8u) {
				for (int f = 0; f < 8; f++, sent++) {
					int16_t out[128];
					radio_block(out);
					for (int i = 0; i < 128; i++, n++) {     /* a tone has no corners: a jump of its slope is a pop */
						double slope = out[i] - last;
						if (n > 44100u && fabs(slope - prev) > 400 * (what == 1 ? .5 : 1)) gaps++;
						prev = slope; last = out[i];
					}
				}
			}
		}
		printf("%s %s: %u corners in the sound, %u samples lost in 30 s\n", gaps || lost ? "FAIL" : "ok  ", what == 2 ? "voice   " : what ? "FM radio" : "receiver", gaps, lost);
		bad += gaps || lost;
	}
	return bad;
}
'''


def main():
    if not os.path.exists(APP):
        print('speaker: skipped (no apps checkout)')
        return 0
    s = open(APP, encoding='utf8').read().replace('\r\n', '\n')
    ring = re.search(r'typedef struct \{[^}]*\} SRing_t;\n(#define[^\n]*\n)+', s).group(0)
    put = re.search(r'static void ring_put\(.*?\n\}\n', s, re.S).group(0)
    mix = s[s.index('typedef struct {                         /* one source'):s.index('/* ---- the sound: a tone')]
    for a, b in (x.split('=') for x in sys.argv[1:]):       # NAME=VALUE: another figure, to see the test fail
        ring = re.sub(r'(#define %s\s+)\S+' % a, r'\g<1>' + b, ring)
    out = os.path.join(ROOT, 'build', 'host')
    os.makedirs(out, exist_ok=True)
    c, exe = os.path.join(out, 'speaker_host_%d.c' % os.getpid()), os.path.join(out, 'speaker_host_%d.exe' % os.getpid())
    try:
        open(c, 'w', encoding='utf8').write(HEAD + ring + WORLD + put + mix + MAIN)
        subprocess.run(['gcc', '-std=gnu11', '-O1', '-Wall', '-o', exe, c, '-lm'], check=True)
        return 1 if subprocess.run([exe]).returncode else 0
    finally:
        for f in (c, exe):
            if os.path.exists(f):
                os.remove(f)


if __name__ == '__main__':
    sys.exit(main())
