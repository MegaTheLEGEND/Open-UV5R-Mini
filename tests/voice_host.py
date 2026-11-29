#!/usr/bin/env python3
"""Test src/radio/voice.c on the PC: a tone as 10-bit samples at a quarter of the transmitter's rate (a little off) must
come out as the same tone at one level, loud or quiet; silence stays quiet; a sampler that stops means silence.

    python tests/voice_host.py            (numpy, host gcc)
"""
import os
import subprocess
import sys

import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
C = r'''
#include <stdio.h>
#include <stdlib.h>
#include "radio/voice.h"
int main(int c, char **v) {                 /* stdin: 10-bit samples as text; args: mic samples per 128 frames, as a fraction of 1000 */
	static Voice_t m; int16_t lr[256]; double per = atof(v[1]), due = 0; int x, end = 0, idle = 0; (void)c;
	VOICE_Reset(&m);
	while (idle < 20) {
		for (due += per; due >= 1 && !end; due -= 1)
			if (scanf("%d", &x) == 1) VOICE_Put(&m, (uint16_t)x); else end = 1;
		if (end) idle++;
		VOICE_Get(&m, lr, 128, 4);
		for (int i = 0; i < 128; i++) { if (lr[2*i] != lr[2*i+1]) return 2; printf("%d\n", lr[2*i]); }
	}
	return 0;
}
'''
fails = 0


def check(ok, what):
    global fails
    fails += not ok
    print('%-60s %s' % (what, 'ok' if ok else 'FAIL'))


def main():
    d = os.path.join(ROOT, 'build', 'voice')
    os.makedirs(d, exist_ok=True)
    src, exe = os.path.join(d, 't.c'), os.path.join(d, 't.exe')
    open(src, 'w').write(C)
    subprocess.check_call(['gcc', '-O1', '-Wall', '-Wextra', '-I' + os.path.join(ROOT, 'src'), src, os.path.join(ROOT, 'src', 'radio', 'voice.c'), '-o', exe])
    rng = np.random.default_rng(1)

    def run(x, per=32.0):
        t = '\n'.join(str(int(v)) for v in np.clip(np.round(x), 0, 1023))
        return np.array([int(v) for v in subprocess.run([exe, str(per)], input=t, capture_output=True, text=True, check=True).stdout.split()])

    rate = 44100.0
    mic = rate / 4
    n = int(3 * mic)
    t = np.arange(n) / mic
    for per in (32.0, 31.5, 32.6):              # the sampler a little slow or fast
        for amp in (40, 120, 400):
            for dc in (512, 420):
                y = run(dc + amp * np.sin(2 * np.pi * 800 * t) + rng.normal(0, 1, n), per)
                s = y[int(rate):int(rate) + 65536].astype(float)
                f = np.abs(np.fft.rfft(s * np.hanning(len(s))))
                k = int(np.argmax(f[20:]) + 20)
                hz = k * rate / len(s)
                e = f ** 2
                snr = 10 * np.log10(e[k - 6:k + 7].sum() / (e[30:].sum() - e[k - 6:k + 7].sum()))
                want = 800 * per / 32.0
                check(abs(hz - want) < 6 and 8000 < s.max() < 15001 and snr > 18,
                      'per %.1f amp %3d dc %3d: %4.0f Hz, peak %5d, SNR %4.1f dB' % (per, amp, dc, hz, s.max(), snr))
    y = run(512 + rng.normal(0, 1, n))
    check(np.abs(y).max() < 2500, 'silence: peak %d' % np.abs(y).max())
    # half of a wave only (if the board's amplifier cuts the other half)
    y = run(np.maximum(0, 200 * np.sin(2 * np.pi * 800 * t)))
    check(y.max() > 5000, 'half a wave still gives a tone: peak %d' % y.max())
    check(not y[-1280:].any(), 'the sampler stops: silence')
    print('voice_host: ' + ('all passed' if not fails else '%d FAILED' % fails))
    return fails != 0


if __name__ == '__main__':
    sys.exit(main())
