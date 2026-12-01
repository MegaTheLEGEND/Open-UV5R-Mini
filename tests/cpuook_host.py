#!/usr/bin/env python3
"""The detector of tests/cpuook_app.c on the PC: a made-up remote control (24 bits, EV1527) as an FM receiver 200 kHz wide gives it, with
noise; the durations found go to src/radio/ook.c.   python tests/cpuook_host.py"""
import ctypes, os, subprocess, sys
import numpy as np
from scipy import signal
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'build', 'host')
os.makedirs(OUT, exist_ok=True)
src = open(os.path.join(ROOT, 'tests', 'cpuook_app.c'), encoding='utf-8').read()
det = src[src.index('// DETECTOR:'):src.index('// DETECTOR END')]
c = os.path.join(OUT, 'cpuook.c')
open(c, 'w').write('''#include <stdbool.h>
#include <stdint.h>
#include "radio/ook.c"
''' + det + '''
static int32_t room[MAX_D];
void forget(void) { s_d.hiss = s_d.ref = s_d.clip = s_d.w1 = s_d.w2 = 0; }
uint32_t run(const int32_t *x, uint32_t n, OokCode_t *o, uint32_t *pulses, uint32_t *low)
{
	det_reset(room);
	for (; n >= 512u; n -= 512u, x += 512)
		det_feed(x, 512);
	*pulses = s_d.pulses;
	*low = s_d.lowest;
	OOK_Princeton(room, s_d.n, o);
	return s_d.n;
}
''')
dll = os.path.join(OUT, 'cpuook.dll' if os.name == 'nt' else 'cpuook.so')
subprocess.run(['gcc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-shared', '-fPIC', '-I', os.path.join(ROOT, 'src'), '-o', dll, c], check=True)
L = ctypes.CDLL(dll)


class Code(ctypes.Structure):
    _fields_ = [('ok', ctypes.c_bool), ('bits', ctypes.c_uint8), ('key', ctypes.c_uint32), ('te', ctypes.c_uint16), ('frames', ctypes.c_uint8), ('other', ctypes.c_uint8)]


FS, KEY = 600000, 0x5A3C71
rng = np.random.default_rng(1)
BW = 200000                                               # of the receiver, as if
FIR = lambda: signal.firwin(201, BW / 2, fs=FS)


def keyed(te, frames):
    d = []
    for _ in range(frames):
        d += [(1, te), (0, 31 * te)]
        for b in range(23, -1, -1):
            one = KEY >> b & 1
            d += [(1, 3 * te if one else te), (0, te if one else 3 * te)]
    return np.concatenate([np.full(round(t * FS / 1e6), float(v)) for v, t in d])


def samples(env, snr, offset, dc):                        # snr: dB in the 200 kHz of the filter
    n = len(env)
    z = env * np.exp(2j * np.pi * offset * np.arange(n) / FS)
    z = z + (rng.normal(size=n) + 1j * rng.normal(size=n)) * np.sqrt(FS / BW / 2) * 10 ** (-snr / 20)
    z = np.convolve(z, FIR(), 'same')
    f = np.angle(z[1:] * np.conj(z[:-1])) * FS / 2 / np.pi
    return (f / 75000 * 50000 + dc).astype(np.int32)


def go(x):
    o, p, q = Code(), ctypes.c_uint32(), ctypes.c_uint32()
    x = np.ascontiguousarray(x, dtype=np.int32)
    n = L.run(x.ctypes.data_as(ctypes.POINTER(ctypes.c_int32)), len(x), ctypes.byref(o), ctypes.byref(p), ctypes.byref(q))
    return n, o, p.value, q.value


bad = 0


def check(what, ok):
    global bad
    bad += not ok
    print('%-64s %s' % (what, 'ok' if ok else 'FAILED'))


quiet = np.zeros(FS // 4)
for BW in (200000, 140000, 100000, 70000):
    L.forget()
    go(samples(np.zeros(FS), 10, 0, 0))                    # the hiss learnt
    n, o, p, q = go(samples(np.zeros(2 * FS), 10, 0, 0))
    check('%d kHz wide, only hiss, 2 s: no code, %d pulses, quiet %d' % (BW // 1000, p, q), not o.ok and p < 6)
    for te in (265, 350, 450):
        for snr in (30, 20, 15) if BW > 100000 else (30, 20):   # the radio's false pulses with another detector were as at 160 kHz
            for off in (0, BW * 3 // 10):
                n, o, p, q = go(samples(np.concatenate([quiet, keyed(te, 6)]), snr, off, 3000))
                check('  te %d us, %d dB, %d kHz off: code %06X x%d te %d, quiet %d' % (te, snr, off // 1000, o.key, o.frames, o.te, q),
                      o.ok and o.key == KEY and o.frames >= 2 and abs(o.te - te) < te / 8 and p > 100)
    for snr in (12, 10, 8):
        n, o, p, q = go(samples(np.concatenate([quiet, keyed(350, 6)]), snr, 0, 0))
        print('      (te 350, %d dB: %s x%d, %d pulses, quiet %d)' % (snr, 'code' if o.ok and o.key == KEY else 'none', o.frames, p, q))
    n, o, p, q = go(samples(np.ones(FS), 30, 0, 0))
    check('  a carrier all the time: no code, %d pulses' % p, not o.ok and p < 6)
sys.exit(bool(bad))
