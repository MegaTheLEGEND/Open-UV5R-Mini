#!/usr/bin/env python3
"""P25 (UV-5R-Mini-Apps/p25, or UV5R_APPS) on the PC: its P25 receiver (c4fm.c, fed at 24 000 a second as from the receive-audio
wire) and its control channel reader (tsbk.c). A control channel is made from the published description (the site, the network,
the bands, grants and updates, a maker's own), sent as C4FM at the wire's rate with noise and the wire's DC level, with some samples
left out as the app misses them, and the system, the site and the calls with their frequencies must come out.
    python tests/p25_host.py"""
import ctypes, os, random, subprocess, sys
import numpy as np
from scipy import signal
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
APPS = os.environ.get('UV5R_APPS') or os.path.join(os.path.dirname(ROOT), 'UV-5R-Mini-Apps')
A = os.path.join(APPS, 'p25')
OUT = os.path.join(ROOT, 'build', 'host')
os.makedirs(OUT, exist_ok=True)
dll = os.path.join(OUT, 'p25.dll' if os.name == 'nt' else 'p25.so')
stub = os.path.join(OUT, 'p25_stub.c')
open(stub, 'w').write('''#include "c4fm.h"
#include "tsbk.h"
uint32_t gNow = 1000;
void C4FM_Tsbk(const uint8_t *m) { P25_Tsbk(m, gNow); }
uint8_t gVo[4096][18]; uint32_t gNvo;
void C4FM_Voice(const uint8_t *m) { if (gNvo < 4096u) for (int i = 0; i < 18; i++) gVo[gNvo][i] = m[i]; gNvo++; }
void C4FM_Lc(const uint8_t *m) { (void)m; }
void C4FM_Es(const uint8_t *m) { (void)m; }
''')
subprocess.run(['gcc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-Wno-stringop-overflow', '-Wno-array-parameter', '-shared', '-fPIC',
                '-I', A, '-o', dll, stub, os.path.join(A, 'c4fm.c'), os.path.join(A, 'tsbk.c')], check=True)
if os.name == 'nt' and os.path.isdir('C:/msys64/mingw64/bin'):
    os.add_dll_directory('C:/msys64/mingw64/bin')
L = ctypes.CDLL(dll)
ROOM = (ctypes.c_uint64 * 1000)()
bad = 0


class Call(ctypes.Structure):
    _fields_ = [('tg', ctypes.c_uint16), ('opts', ctypes.c_uint8), ('known', ctypes.c_bool), ('src', ctypes.c_uint32), ('freq', ctypes.c_uint32),
                ('at', ctypes.c_uint32), ('slots', ctypes.c_uint8), ('slot', ctypes.c_uint8)]


class P25(ctypes.Structure):
    _fields_ = [('wacn', ctypes.c_uint32), ('cc', ctypes.c_uint32), ('sys', ctypes.c_uint16), ('rfss', ctypes.c_uint8), ('site', ctypes.c_uint8),
                ('bands', ctypes.c_uint8), ('msgs', ctypes.c_uint32), ('grants', ctypes.c_uint32), ('call', Call * 6)]


class State(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in ('syncs', 'nids', 'nid_bad', 'tsbk_ok', 'tsbk_bad', 'ldus', 'lost')] + \
               [('nac', ctypes.c_uint16), ('duid', ctypes.c_uint8), ('dev', ctypes.c_float), ('off', ctypes.c_float), ('eye', ctypes.c_float)]


G, S = P25.in_dll(L, 'gP25'), State.in_dll(L, 'gC4fm')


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


def b(v, n): return list(v.to_bytes(n, 'big'))


def tsbk(op, args, last, mfid=0):
    return bytes([last << 7 | op, mfid]) + bytes(args)


BASE = 851006250 // 5
IDEN = tsbk(0x3D, b(1 << 60 | 100 << 51 | 0 << 42 | 50 << 32 | BASE, 8), 0)          # band 1, 6.25 kHz steps from 851.00625 MHz
IDVU = tsbk(0x34, b(2 << 60 | 4 << 56 | 0 << 42 | 100 << 32 | 762006250 // 5, 8), 0)
TDMA = tsbk(0x33, b(3 << 60 | 3 << 56 | 0 << 42 | 100 << 32 | BASE, 8), 1)
NET = tsbk(0x3B, [0] + b(0xABCDE << 12 | 0x123, 4) + b(0x1003, 2) + [0x70], 0)
RFSS = tsbk(0x3A, [0] + b(0x123, 2) + [1, 9] + b(0x1003, 2) + [0x70], 0)
GRANT = tsbk(0x00, [0x44] + b(0x1005, 2) + b(1001, 2) + b(1234567, 3), 1)
UPD = tsbk(0x02, b(0x1007, 2) + b(1002, 2) + b(0x1009, 2) + b(1003, 2), 0)
MOT = tsbk(0x02, [0x80] + b(0x100B, 2) + b(1004, 2) + b(777, 3), 0, 0x90)
OTHER = tsbk(0x3C, [1, 2, 3, 4, 5, 6, 7, 8], 1)
LEVEL = {1: 3, 0: 1, 2: -1, 3: -3}


def golay23(d):
    r = d << 11
    for i in range(22, 10, -1):
        if r >> i & 1:
            r ^= 0xC75 << (i - 11)
    return d << 11 | r


HAM15 = (1, 2, 4, 8, 3, 5, 6, 7, 9, 10, 11, 12, 13, 14, 15)           # what each bit adds to the check, bit 0 first
RUNS = (((0, 23, 1),), ((69, 1, 0), (0, 22, 0)), ((66, 2, 0), (1, 21, 1)), ((64, 3, 0), (1, 20, 0)), ((61, 4, 0), (2, 11, 1)),
        ((35, 13, 0), (2, 2, 0)), ((8, 15, 0),), ((53, 7, 1),))


def voice_frame(rng):
    """the 144 bits of a voice frame, its 88 at random: four Golay words, three Hamming, 7 plain bits; mixed and laid out as sent"""
    c = [golay23(int(x)) for x in rng.integers(0, 4096, 4)]
    for x in rng.integers(0, 2048, 3):
        w, s = int(x) << 4, 0
        for i in range(4, 15):
            s ^= HAM15[i] * (w >> i & 1)
        c.append(w | s)
    c.append(int(rng.integers(0, 128)))
    n, p, out = (23, 23, 23, 23, 15, 15, 15, 7), 16 * (c[0] >> 11), [0] * 144
    for w in range(1, 7):
        for j in range(n[w] - 1, -1, -1):
            p = (173 * p + 13849) & 0xFFFF
            c[w] ^= (p >> 15) << j
    for w in range(8):
        j = n[w]
        for a, m, hi in RUNS[w]:
            for _ in range(m):
                j -= 1
                out[2 * a + (not hi)] = c[w] >> j & 1
                a, hi = a + 3, not hi
    return out


def wire(sym, snr, rng, drop=0.0, inv=False, run=3, amp=120):
    """the receive-audio wire as the system reads it: 24 000 a second, 5 a symbol, DC 470 counts, x16; drop: the share of samples
    filled in (runs of `run`) while the ADC reads something else (driver/wire.h)"""
    u = np.zeros(len(sym) * 5)
    u[::5] = [LEVEL[s] * (-1 if inv else 1) for s in sym]
    x = np.convolve(u, signal.firwin(41, 2600, fs=24000) * 5, 'same') / 3 * amp
    x += rng.standard_normal(len(x)) * amp * 10 ** (-snr / 20)
    x = (np.clip(np.round(x + 470), 0, 1023).astype(np.int32) - 512) * 16       # the converter's own steps
    x = x.astype(np.int16)
    if drop:
        keep = np.ones(len(x), bool)
        i = 0
        while i < len(x):
            if rng.random() < drop / run:
                keep[i:i + run] = False
                i += run
            i += 1
        for i in np.flatnonzero(~keep):        # the system puts the last sample in their place, so the timing stays
            x[i] = x[i - 1] if i else 0
    return x


def run(x):
    L.P25_Reset()
    L.C4FM_Reset(ROOM)
    for k in range(0, len(x) - 31, 32):
        blk = x[k:k + 32].copy()
        L.C4FM_Feed24(blk.ctypes.data_as(ctypes.c_void_p), 32)
        L.C4FM_Poll()


rnd = random.Random(7)
sym = [rnd.randrange(4) for _ in range(200)]
for i in range(30):
    sym += frame(0x2A5, 7, [d for m in [[IDEN, NET, GRANT], [RFSS, UPD, OTHER], [MOT, IDVU, TDMA]][i % 3] for d in coded(m)])
sym += [rnd.randrange(4) for _ in range(100)]
for snr, drop, inv, least, amp in ((40, 0, False, 90, 120), (20, 0, False, 88, 120), (20, 0.02, False, 88, 120), (14, 0.02, False, 85, 120), (20, 0, True, 88, 120),
                                     (14, 0, False, 60, 120), (20, 0, False, 85, 14), (14, 0, False, 60, 14), (20, 0, False, 60, 7)):
    run(wire(sym, snr, np.random.default_rng(1), drop, inv, amp=amp))
    calls = {c.tg: c for c in G.call if c.tg}
    ok = S.tsbk_ok >= least and G.wacn == 0xABCDE and G.sys == 0x123 and (G.rfss, G.site) == (1, 9) and G.cc == 85102500
    ok &= sorted(calls) == [1001, 1002, 1003, 1004]
    ok &= 1001 in calls and calls[1001].freq == 85103750 and calls[1001].src == 1234567 and calls[1001].opts == 0x44
    ok &= 1002 in calls and calls[1002].freq == 85105000 and 1004 in calls and calls[1004].src == 777 and calls[1004].freq == 85107500
    check(ok, 'SNR %d dB, levels +-%d counts%s%s: %d of 90 messages, the network, the site, four calls on their frequencies' % (
        snr, amp, ', %d %% of samples filled in' % round(drop * 100) if drop else '', ', upside down' if inv else '', S.tsbk_ok))
run(np.random.default_rng(3).standard_normal(24000 * 20).astype(np.float32).__mul__(1500).astype(np.int16))
check(G.msgs == 0 and G.grants == 0, 'nothing out of 20 s of noise (%d syncs)' % S.syncs)

# a call in noise: its voice words read by how sure each symbol is, and carried over headers that cannot be read
VOICE = (112, 256, 440, 624, 808, 992, 1176, 1360, 1536)
NVO, VO = ctypes.c_uint32.in_dll(L, 'gNvo'), (ctypes.c_uint8 * 18 * 4096).in_dll(L, 'gVo')
rng = np.random.default_rng(6)
sym, sent = [int(x) for x in rng.integers(0, 4, 200)], []
for k in range(40):
    bits = [0] * 1680
    for v in VOICE:
        f = voice_frame(rng)
        bits[v:v + 144] = f
        sent.append(bytes(int(''.join(map(str, f[i:i + 8])), 2) for i in range(0, 144, 8)))
    sym += frame(0x2A5, 10 if k % 2 else 5, [bits[i] << 1 | bits[i + 1] for i in range(112, 1680, 2)])
sym += frame(0x2A5, 3, [])
PROTECTED = np.ones(144, bool)
PROTECTED[[2 * (53 + 3 * i) + i % 2 for i in range(7)]] = False        # the seven plain bits
for snr, least in ((20, 360), (8, 300), (6, 150)):
    NVO.value = 0
    run(wire(sym, snr, np.random.default_rng(2)))
    got = {np.unpackbits(np.array(VO[i], np.uint8))[PROTECTED].tobytes() for i in range(min(NVO.value, 4096))}
    n = sum(np.unpackbits(np.frombuffer(f, np.uint8))[PROTECTED].tobytes() in got for f in sent)
    check(n >= least and NVO.value <= 360, 'voice, SNR %d dB a sample: %d of 360 frames with every protected bit right, %d given, %d headers not read' % (snr, n, NVO.value, S.nid_bad))
print('p25_host: ' + ('all passed' if not bad else '%d failed' % bad))
sys.exit(bool(bad))
