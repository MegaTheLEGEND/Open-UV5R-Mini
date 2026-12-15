#!/usr/bin/env python3
"""The four-level P25 receiver (UV-5R-Mini-Apps/p25fm/c4fm.c, or UV5R_APPS) on the PC. Control channel and voice frames are made from the
published description, sent as C4FM, received as an FM broadcast receiver would (600 kHz, a filter 200 kHz wide, noise, off frequency,
the clock a little off) and given to it as samples.   python tests/c4fm_host.py [recording.sdriq MHz]
With a recording (SDRangel, 24 bit) its control channel is decoded too."""
import ctypes, os, random, struct, subprocess, sys
import numpy as np
from scipy import signal
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
APPS = os.environ.get('UV5R_APPS') or os.path.join(os.path.dirname(ROOT), 'UV-5R-Mini-Apps')
OUT = os.path.join(ROOT, 'build', 'host')
os.makedirs(OUT, exist_ok=True)
dll = os.path.join(OUT, 'c4fm.dll' if os.name == 'nt' else 'c4fm.so')
stub = os.path.join(OUT, 'c4fm_stub.c')
open(stub, 'w').write('''#include "c4fm.h"
uint8_t gT[4096][10], gV[4096][18], gLc[512][9], gEs[512][12]; uint32_t nT, nV, nL, nE;
#define PUT(a, n, p) for (unsigned i = 0; i < sizeof a[0]; i++) a[n % (sizeof a / sizeof a[0])][i] = p[i]; n++
void C4FM_Tsbk(const uint8_t *m) { PUT(gT, nT, m); }
void C4FM_Voice(const uint8_t *m) { PUT(gV, nV, m); }
void C4FM_Lc(const uint8_t *m) { PUT(gLc, nL, m); }
void C4FM_Es(const uint8_t *m) { PUT(gEs, nE, m); }
''')
subprocess.run(['gcc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-Wno-unknown-warning-option', '-Wno-stringop-overflow', '-Wno-array-parameter', '-shared', '-fPIC',
                '-I', os.path.join(APPS, 'p25fm'), '-o', dll, stub, os.path.join(APPS, 'p25fm', 'c4fm.c')], check=True)
L = ctypes.CDLL(dll)
FS, SPS = 600000, 125
ROOM = (ctypes.c_uint64 * 800)()
bad = 0


class State(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in ('syncs', 'nids', 'nid_bad', 'tsbk_ok', 'tsbk_bad', 'ldus', 'lost')] + \
               [('nac', ctypes.c_uint16), ('duid', ctypes.c_uint8), ('dev', ctypes.c_float), ('off', ctypes.c_float), ('eye', ctypes.c_float)]


S = State.in_dll(L, 'gC4fm')


def check(ok, what):
    global bad
    bad += not ok
    print(('ok    ' if ok else 'FAIL  ') + what, flush=True)


def crc(d):
    c = 0
    for x in d:
        c ^= x << 8
        for _ in range(8):
            c = (c << 1 ^ 0x1021 if c & 0x8000 else c << 1) & 0xFFFF
    return c ^ 0xFFFF


CODE = [[0x2, 0xC, 0x1, 0xF], [0xE, 0x0, 0xD, 0x3], [0x9, 0x7, 0xA, 0x4], [0x5, 0xB, 0x6, 0x8]]


def coded(m):
    m = m + crc(m).to_bytes(2, 'big')
    d = [m[i >> 2] >> (6 - 2 * (i & 3)) & 3 for i in range(48)] + [0]
    st, pairs = 0, []
    for x in d:
        c = CODE[st][x]
        pairs.append((c >> 2, c & 3))
        st = x
    return [x for i in [i for k in range(4) for i in range(k, 49, 4)] for x in pairs[i]]


def dibits(v, nbits):
    return [v >> (nbits - 2 - i) & 3 for i in range(0, nbits, 2)]


def nid(nac, duid):
    v = nac << 4 | duid
    r = v << 47
    for i in range(62, 46, -1):
        if r >> i & 1:
            r ^= 0o6331141367235453 << (i - 47)
    return (v << 47 | r) << 1


def frame(nac, duid, data):
    d, out, k = dibits(0x5575F5FF77FF, 48) + dibits(nid(nac, duid), 64) + data, [], 0
    while k < len(d):
        if len(out) % 36 == 35:
            out.append(2)
        else:
            out.append(d[k])
            k += 1
    while len(out) % 36 != 35:
        out.append(0)
    return out + [2]


def ham(h):
    w = h << 4
    for i, c in enumerate((14, 13, 11, 7, 3, 12)):
        if h >> (5 - i) & 1:
            w ^= c
    return w


def ldu(nac, duid, info, rnd):
    info += ''.join(rnd.choice('01') for _ in range(144 - len(info)))        # the Reed-Solomon part: not looked at
    total, voice = [0] * (1680 - 112), []
    hexes = [int(info[i * 6:i * 6 + 6], 2) for i in range(24)]
    for g, at in enumerate((400, 584, 768, 952, 1136, 1320)):
        w = ''.join('{:010b}'.format(ham(h)) for h in hexes[g * 4:g * 4 + 4])
        total[at - 112:at - 112 + 40] = [int(c) for c in w]
    for at in (112, 256, 440, 624, 808, 992, 1176, 1360, 1536):
        v = [rnd.randrange(2) for _ in range(144)]
        total[at - 112:at - 112 + 144] = v
        voice.append(bytes(int(''.join(map(str, v[i:i + 8])), 2) for i in range(0, 144, 8)))
    return frame(nac, duid, [total[i] * 2 + total[i + 1] for i in range(0, len(total), 2)]), voice


LEVEL = {1: 3, 0: 1, 2: -1, 3: -3}
SHAPE = signal.firwin(1251, 2400, fs=FS, window=('kaiser', 4))
SHAPE *= SPS / SHAPE.sum()


def air(sym, cn, offset=0, ppm=0, wide=200000, seed=1, up=1):
    """sym -> samples of the FM block; cn: the carrier over the noise in 12.5 kHz, dB"""
    u = np.zeros(len(sym) * SPS)
    u[::SPS] = [LEVEL[s] * up for s in sym]
    f = signal.fftconvolve(u, SHAPE, 'same') * 600 + offset
    if ppm:
        t = np.arange(0, len(f) - 1, 1 + ppm * 1e-6)
        f = np.interp(t, np.arange(len(f)), f)
    r = np.random.default_rng(seed)
    x = np.exp(2j * np.pi * np.cumsum(f) / FS)
    x = x + (r.standard_normal(len(x)) + 1j * r.standard_normal(len(x))) * np.sqrt(10 ** (-cn / 10) / 12500 * FS / 2)
    z = signal.fftconvolve(x, signal.firwin(301, wide / 2, fs=FS), 'same')
    return np.angle(z[1:] * np.conj(z[:-1])) * FS / 2 / np.pi * 50000 / 75000


def run(x):
    L.C4FM_Reset(ROOM)
    for n in ('nT', 'nV', 'nL', 'nE'):
        ctypes.c_uint32.in_dll(L, n).value = 0
    x = np.asarray(np.round(x), dtype=np.int32)
    for k in range(0, len(x) - 511, 512):
        b = x[k:k + 512].copy()
        L.C4FM_Feed(b.ctypes.data_as(ctypes.c_void_p), 512)
        L.C4FM_Poll()

    def got(a, n, size):
        c = min(ctypes.c_uint32.in_dll(L, n).value, 512)
        v = (ctypes.c_uint8 * size * c).in_dll(L, a)
        return [bytes(v[i]) for i in range(c)]
    return dict(t=got('gT', 'nT', 10), v=got('gV', 'nV', 18), l=got('gLc', 'nL', 9), e=got('gEs', 'nE', 12))


if len(sys.argv) < 3:
    rnd = random.Random(5)
    msgs = [bytes([(0x80 if i % 3 == 2 else 0) | 0x3A, 0] + [rnd.randrange(256) for _ in range(8)]) for i in range(90)]
    sym = [rnd.randrange(4) for _ in range(200)]
    for i in range(0, 90, 3):
        sym += frame(0x2A5, 7, [d for m in msgs[i:i + 3] for d in coded(m)])
    sym += [rnd.randrange(4) for _ in range(100)]
    for cn, off, ppm, least in ((60, 0, 0, 90), (30, 0, 0, 90), (30, 2500, 0, 90), (30, -2500, 60, 90), (22, 0, 0, 85), (20, 800, 0, 60)):
        g = run(air(sym, cn, off, ppm))['t']
        check(len(g) >= least and all(m in msgs for m in g), 'control channel, C/N %d dB, %+d Hz, %+d ppm: %d of 90, none wrong' % (cn, off, ppm, len(g)))
    check(S.nac == 0x2A5, 'the NAC')
    g = run(air(sym, 30, 0, 0, up=-1))['t']
    check(len(g) == 90, 'upside down (a mirrored harmonic): %d of 90' % len(g))
    lc, es = '{:072b}'.format(0x1234 << 24 | 0x056789), '{:096b}'.format(0x80 << 16)
    sym, want = [rnd.randrange(4) for _ in range(200)], []
    for i in range(12):
        s, v = ldu(0x2A5, 10 if i & 1 else 5, es if i & 1 else lc, rnd)
        sym += s
        want += v
    sym += [rnd.randrange(4) for _ in range(100)]
    for cn, errs in ((60, 15), (30, 15), (22, 200)):
        g = run(air(sym, cn, 700))
        n = sum(bin(a ^ b).count('1') for x, y in zip(g['v'], want) for a, b in zip(x, y)) if len(g['v']) == len(want) else -1
        check(0 <= n <= errs, 'voice, C/N %d dB: %d frames of %d, %d wrong bits of %d' % (cn, len(g['v']), len(want), n, 144 * len(want)))
        check(len(g['l']) == 6 and all(x[4:6] == b'\x12\x34' for x in g['l']) and all(x[9] == 0x80 for x in g['e']), 'its talkgroup and its algorithm')
    g = run(np.random.default_rng(3).standard_normal(FS * 20) * 15000)
    check(not g['t'] and not g['v'], 'nothing out of 20 s of noise (%d syncs)' % S.syncs)
else:
    f, want = sys.argv[1], float(sys.argv[2]) * 1e6
    h = open(f, 'rb').read(32)
    fs, fc = struct.unpack_from('<IQ', h)
    raw = np.fromfile(f, dtype=np.int32, offset=32).astype(np.float32)
    x = raw[0::2] + 1j * raw[1::2]
    x *= np.exp(-2j * np.pi * ((want - fc) / fs * np.arange(len(x)) % 1)).astype(np.complex64)
    x = signal.resample_poly(x, FS // 1000, fs // 1000).astype(np.complex64)
    for wide in (9000, 12500, 25000, 100000, 200000):
        z = signal.oaconvolve(x, signal.firwin(801, wide / 2, fs=FS).astype(np.float32), 'same')
        g = run(np.angle(z[1:] * np.conj(z[:-1])) * FS / 2 / np.pi * 50000 / 75000)
        print('recording, %6d Hz wide: %d syncs, %d NIDs (%d bad), NAC %03X, %d messages, %d bad, %d voice units %s %s' % (
            wide, S.syncs, S.nids, S.nid_bad, S.nac, S.tsbk_ok, S.tsbk_bad, S.ldus, [x.hex() for x in g['l'][:4]], [x.hex() for x in g['e'][:3]]), flush=True)
sys.exit(bool(bad))
