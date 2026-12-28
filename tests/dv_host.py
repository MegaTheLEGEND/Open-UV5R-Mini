#!/usr/bin/env python3
"""YSF, D-STAR, DPMR and M17 (UV-5R-Mini-Apps, or UV5R_APPS): made-up calls, built here from the standards' descriptions, through an FM receiver with
noise, a wrong frequency and either polarity: every voice frame must come out bit for bit and the names right; an encrypted call and
noise must stay silent. Then the apps themselves in voice_app_host.py's made-up radio: slow turns of the main loop, the squelch
muting. The files the four share must be the same. python tests/dv_host.py"""
import ctypes, itertools, os, re, subprocess, sys
import numpy as np
from scipy.signal import fftconvolve, firwin, lfilter
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
APPS = os.environ.get('UV5R_APPS') or os.path.join(os.path.dirname(ROOT), 'UV-5R-Mini-Apps')
MODES = ('ysf', 'dstar', 'dpmr', 'm17')
if not os.path.isdir(os.path.join(APPS, 'm17')):
    print('dv_host: no YSF, D-STAR, DPMR and M17 in the apps repo: skipped')
    sys.exit(0)
bad = 0


def check(ok, what):
    global bad
    bad += not ok
    print(('ok    ' if ok else 'FAIL  ') + what, flush=True)


# ---- the senders. A symbol: 01 +3, 00 +1, 10 -1, 11 -3
LEVEL = {(0, 1): 3, (0, 0): 1, (1, 0): -1, (1, 1): -3}


def bits(b, n=8):
    return [v >> (n - 1 - i) & 1 for v in b for i in range(n)]


def num(b):
    return int(''.join(map(str, b)), 2)


def syms(b):
    return [LEVEL[int(b[i]), int(b[i + 1])] for i in range(0, len(b), 2)]


def conv5(b):                                     # K=5: 1+D3+D4, 1+D+D2+D4
    o, s = [], [0] * 4
    for x in list(b) + [0] * 4:
        o += [x ^ s[2] ^ s[3], x ^ s[0] ^ s[1] ^ s[3]]
        s = [x] + s[:3]
    return o


def golay(d):                                     # (24,12)
    r = d << 11
    for k in range(22, 10, -1):
        if r >> k & 1:
            r ^= 0xC75 << (k - 11)
    w = d << 11 | r
    w = w << 1 | bin(w).count('1') & 1
    return [w >> (23 - i) & 1 for i in range(24)]


def crc16(b):
    c = 0
    for x in list(b) + [0] * 16:
        c = c << 1 | x
        if c & 0x10000:
            c ^= 0x11021
    c ^= 0xFFFF
    return list(b) + [c >> (15 - i) & 1 for i in range(16)]


def pseudo(r, tap, n):
    o = []
    for _ in range(n):
        o.append(r & 1)
        r = r >> 1 | ((r >> tap ^ r) & 1) << 8
    return o


def text(t, n):
    return [ord(c) for c in t.ljust(n)]


def mix(c0):                                      # the pseudorandom bits a voice frame's first word gives
    p = 16 * c0
    while 1:
        p = (173 * p + 13849) & 65535
        yield p >> 15


# DMR's voice frame, which YSF's V/D 1 and DPMR have too: from dmr_host.py
src = open(os.path.join(HERE, 'dmr_host.py')).read()
D = {}
exec('import numpy as np\n' + src[src.index('def bits_of'):src.index('room = (ctypes.c_uint64')], D)


def ambe(rng):                                    # the 49 bits, and their 36 symbols
    v = D['voice_frame'](rng)
    return list(D['READ'][tuple(v)]), syms(v)


# YSF
YSYNC = [-3, 3, 3, 1, 3, -3, 1, 3, -3, 1, -1, 3, 3, -1, 1, -3, 3, 1, -3, 3]
PN = pseudo(0x1C9, 4, 200)
SECOND = (7, 6, 9, 8, 11, 10)
SEQ = [12 * (m >> 1) + (SECOND[q] if m & 1 else q) for q in range(6) for m in range(24)]


def lace(s, w):
    return [s[j + i * w] for j in range(w) for i in range(20)]


def y_block(b, w):
    return lace(syms(conv5(crc16([x ^ PN[i] for i, x in enumerate(b)]))), w)


def fich(fi, fn, ft, dt):
    b = crc16(bits([fi], 2) + [0, 1, 0, 0, 0, 0, 0, 0] + bits([fn], 3) + bits([ft], 3) + [0] * 6 + bits([dt], 2) + [0] * 8)
    return lace(syms(conv5(sum((golay(num(b[12 * i:12 * i + 12])) for i in range(4)), []))), 5)


def vd2(d):
    u = [x ^ PN[i] for i, x in enumerate([d[i] for i in range(27) for _ in range(3)] + d[27:] + [0])]
    return syms([u[(k & 3) * 26 + (k >> 2)] for k in range(104)])


def ham15(d):                                     # (15,11)
    w, s = 0, 0
    for i, c in enumerate((15, 14, 13, 12, 11, 10, 9, 7, 6, 5, 3)):
        if d >> (10 - i) & 1:
            w |= 1 << (14 - i)
            s ^= c
    return w | s


def imbe(rng):                                    # 88 bits, and their 72 symbols
    d = [int(v) for v in rng.integers(0, 2, 88)]
    u = [num(d[12 * i:12 * i + 12]) for i in range(4)] + [num(d[48 + 11 * i:59 + 11 * i]) for i in range(3)] + [num(d[81:])]
    c, m, o, at = [num(golay(x)[:23]) for x in u[:4]] + [ham15(x) for x in u[4:7]] + [u[7]], mix(u[0]), [0] * 144, 0
    for q, n in enumerate((23, 23, 23, 23, 15, 15, 15, 7)):
        for k in range(n):
            o[SEQ[at]] = c[q] >> (n - 1 - k) & 1 ^ (next(m) if 0 < q < 7 else 0)
            at += 1
    return d, syms(o)


def ysf(n, rng, dt, late=False):                  # n tenths of a second
    name = [text(t, 10) for t in ('ALL', 'N0CALL', 'DOWNLINK', 'UPLINK')]
    head = [y_block(bits(name[0] + name[1]), 9), y_block(bits(name[2] + name[3]), 9)]
    ends = sum((h[36 * i:36 * i + 36] for i in range(5) for h in head), [])
    y, sent = [] if late else YSYNC + fich(0, 0, 6, dt) + ends, []
    for f in range(n):
        v = [imbe(rng) if dt == 3 else ambe(rng) for _ in range(5)]
        y += YSYNC + fich(1, f % 7, 6, dt)
        fn = f % 7
        for i in range(5):
            if dt == 2:
                y += y_block(bits(name[fn] if fn < 4 else text('', 10)), 5)[20 * i:20 * i + 20] + vd2(v[i][0])
            elif dt == 0:
                y += (head[fn] if fn < 2 else y_block(bits(text('', 20)), 9))[36 * i:36 * i + 36] + v[i][1]
            else:
                y += v[i][1]
        sent += [d for d, _ in v]
    return y + YSYNC + fich(2, 0, 6, dt) + ends, sent


# DPMR
def dpmr(n, rng, late=False, version=0):          # n half superframes, 0.16 s each
    def address(t):
        a = sum(int(c) * w for c, w in zip(t, (1464100, 146410, 14641, 1331, 121, 11, 1)))
        return [a >> 12, a & 4095]
    part = address('0000042') + address('1234567')

    def control(fn):
        b, c, w = bits([fn], 2) + bits([part[fn]], 12) + [0] * 3 + bits([version], 2) + [0] * 22, 0, []
        for x in b:
            c = (c << 1 & 0x7F) ^ (9 if (c >> 6 ^ x) & 1 else 0)
        b += bits([c], 7)
        for i in range(6):
            p = 0
            for k, g in enumerate((0xE, 7, 0xA, 5, 0xB, 0xC, 6, 3)):
                p ^= g if b[8 * i + k] else 0
            w += b[8 * i:8 * i + 8] + bits([p], 4)
        r = pseudo(0x1FF, 4, 72)
        return syms([w[k % 6 * 12 + k // 6] ^ r[k] for k in range(72)])
    code = 0x135
    for k, a in enumerate((0x070, 0x091, 0x123, 0x236, 0x41C, 0x838)):
        code ^= a if 31 >> k & 1 else 0
    code = [-3 if v else 3 for v in bits([code], 12)]
    h = [syms(bits(bytes.fromhex(t))) for t in ('5FF77D', '7DDFF5')]
    y, sent = [3, 3, -3, -3] * 18, []
    for f in range(1 if late else 0, n):
        v = [ambe(rng) for _ in range(8)]
        q = [s for _, s in v]
        y += h[0] + control(2 * f % 4) + sum(q[:4], []) + code + control((2 * f + 1) % 4) + sum(q[4:], [])
        sent += [d for d, _ in v]
    return y + h[1] + [3, 3, -3, -3] * 9, sent


# D-STAR: a 1 is +1
def d_voice(rng):                                 # 49 bits as mbelib numbers them (the last bit the pitch's lowest), and the 72 sent
    d = [0, 1, 0, 1, 1] + [int(v) for v in rng.integers(0, 2, 43)] + [0]
    s = open(os.path.join(APPS, 'dstar', 'dstarrx.c'), encoding='utf-8').read()
    to = [int(x, 16) for x in re.findall(r'0x\w\w', s[s.index('TO[72]'):].split(';')[0])]
    c0, c1, m, f = golay(num(d[:12])), golay(num(d[12:24]))[:23], mix(num(d[:12])), [[0] * 24 for _ in range(4)]
    f[0] = c0[::-1]
    f[1] = [b ^ next(m) for b in c1][::-1]
    f[2] = d[24:35][::-1]
    f[3] = d[35:49][::-1]
    return d, [f[t >> 5][t & 31] for t in to]


def dstar(n, rng, late=False):                    # n voice frames
    def low(b):
        return [v >> i & 1 for v in b for i in range(8)]
    h, c = [0, 0, 0] + text('RPT2   G', 8) + text('RPT1   B', 8) + text('CQCQCQ', 8) + text('N0CALL', 8) + text('TEST', 4), 0xFFFF
    for b in h:
        c ^= b
        for _ in range(8):
            c = c >> 1 ^ (0x8408 if c & 1 else 0)
    h += [~c & 255, ~c >> 8 & 255]
    e, s, o, k = [], [0, 0], [0] * 660, 0
    for x in low(h) + [0, 0]:
        e += [x ^ s[0] ^ s[1], x ^ s[1]]
        s = [x, s[0]]
    for v in e:
        o[k] = v
        k += 24
        k -= 671 if k >= 672 else 647 if k >= 660 else 0
    r = 0x7F
    for i in range(660):
        x = (r >> 6 ^ r >> 3) & 1
        r = (r << 1 | x) & 127
        o[i] ^= x
    y = [] if late else [1, 0] * 40 + [1, 1, 1, 0, 1, 1, 0, 0, 1, 0, 1, 0, 0, 0, 0] + o
    none = [0x66] * 6
    blocks = [[0x55] + h[5 * i:5 * i + 5] for i in range(8)] + [[0x51, h[40]] + [0x66] * 4, none]
    blocks += [[0x40 + i] + text('HELLO FROM THE BENCH', 20)[5 * i:5 * i + 5] for i in range(4)] + [none] * 6
    it, sent, q = itertools.cycle(blocks), [], []
    for f in range(n):
        d, b = d_voice(rng)
        sent.append(d)
        y += b
        if f % 21 == 0:
            y += [1, 0] * 5 + [1, 1, 0, 1, 0, 0, 0, 1, 1, 0, 1, 0, 0, 0]
            q = []
            continue
        if not q:
            q = [x ^ m for x, m in zip(next(it), [0x70, 0x4F, 0x93] * 2)]
        y += low(q[:3])
        q = q[3:]
    return [2 * v - 1 for v in y + [1, 0] * 16 + [0, 0, 0, 1, 0, 0, 1, 1, 0, 1, 0, 1, 1, 1, 1, 0] + [1, 0] * 20], sent


# M17
MIX = bits(bytes.fromhex('D6B5E23082FF8462BA4E9690D898DD5D0CC85243911DF86E682F35DA14EACD76198DD580D133871357182D2978C3'))


def m17(n, rng, late=False, kind=5):              # n frames of 40 ms
    def name(t):
        v = 0
        for c in reversed(t):
            v = v * 40 + ' ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-/.'.index(c)
        return v.to_bytes(6, 'big')

    def body(t):
        x = [t[(45 * i + 92 * i * i) % 368] ^ MIX[i] for i in range(368)]
        return syms(x)
    lsf, c, sync = b'\xff' * 6 + name('N0CALL/P') + kind.to_bytes(2, 'big') + bytes(14), 0xFFFF, [3, 3, 3, 3, -3, -3, 3, -3]
    for b in lsf:
        c ^= b << 8
        for _ in range(8):
            c = (c << 1 ^ (0x5935 if c & 0x8000 else 0)) & 0xFFFF
    lsf += c.to_bytes(2, 'big')
    e, p1, y, sent = conv5(bits(lsf)), [1] + [1, 0, 1, 1] * 15, [], []
    if not late:
        y += [3, -3] * 96 + sync + body([v for i, v in enumerate(e) if p1[i % 61]])
    for f in range(n):
        k, v = f % 6, [int(x) for x in rng.integers(0, 256, 16)]
        w = int.from_bytes(lsf[5 * k:5 * k + 5], 'big') << 8 | k << 5
        e = conv5(bits((f | (0x8000 if f == n - 1 else 0)).to_bytes(2, 'big') + bytes(v)))
        y += [-s for s in sync] + body(sum((golay(w >> (36 - 12 * j) & 4095) for j in range(4)), []) + [x for i, x in enumerate(e) if i % 12 != 11])
        sent += [bits(v[:8]), bits(v[8:])] if not kind & 2 else [bits(v[:8])] * 2
    return y + [3, 3, 3, 3, 3, 3, -3, 3] * 24, sent


# ---- the air and the receiver: rate, roll-off (0: GMSK), deviation, the filter's width, what a Hz gives
AIR = {'ysf': (4800, .2, 2700, 9000, 3), 'dpmr': (2400, .2, 1050, 5000, 5), 'dstar': (4800, 0, 1200, 6000, 5), 'm17': (4800, .5, 2400, 9000, 3)}


def air(mode, y, snr, rng, off=0, up=1, lead=.4):
    rate, a, dev, width, gain = AIR[mode]
    fs, sps, y = 96000, 96000 // rate, np.asarray(y, float)
    if a:
        x = np.zeros(len(y) * sps)
        x[::sps] = y
        t = np.arange(-8 * sps, 8 * sps + 1) / sps + 1e-9
        h = (np.sin(np.pi * t * (1 - a)) + 4 * a * t * np.cos(np.pi * t * (1 + a))) / (np.pi * t * (1 - (4 * a * t) ** 2))
        f = fftconvolve(x, h, 'same') * dev / 3
    else:
        t = np.arange(-2 * sps, 2 * sps + 1) / sps
        g = np.exp(-2 * (np.pi * .5 * t) ** 2 / np.log(2))
        f = fftconvolve(np.repeat(y, sps), g / g.sum(), 'same') * dev
    n = int(lead * fs)
    s = np.exp(1j * np.r_[np.zeros(n), np.cumsum(f + off) * 2 * np.pi / fs, np.zeros(n)])
    s[:n] = s[-n:] = 0
    s += (rng.standard_normal(len(s)) + 1j * rng.standard_normal(len(s))) * np.sqrt(10 ** (-snr / 10) * fs / width / 2)
    s = lfilter(firwin(161, width / 2, fs=fs), 1, s)
    d = lfilter(firwin(41, 5000, fs=fs), 1, np.angle(s[1:] * np.conj(s[:-1])) * fs / 2 / np.pi)[::4]
    return np.clip(np.round(up * d * gain), -32000, 32000).astype(np.int16)


# ---- the files the four share
for f in ('dv.h', 'dvapp.h', 'dvrx.c', 'dvfec.c', 'dvoice.c'):
    have = [open(os.path.join(APPS, m, f), 'rb').read() for m in MODES if os.path.exists(os.path.join(APPS, m, f))]
    check(len(have) == (3 if f == 'dvoice.c' else 4) and len(set(have)) == 1, f + ' is the same in all of them')

# ---- the receivers and the voice coders
OUT = os.path.join(ROOT, 'build', 'host_dv', str(sum(APPS.encode())))
os.makedirs(OUT, exist_ok=True)
if os.name == 'nt' and os.path.isdir('C:/msys64/mingw64/bin'):
    os.add_dll_directory('C:/msys64/mingw64/bin')
ENV = dict(os.environ, PATH=os.environ['PATH'] + os.pathsep + r'C:\msys64\mingw64\bin')
BENCH = r"""
#include "dv.h"
#include <string.h>
#ifdef _WIN32
#define EXPORT __declspec(dllexport)
#else
#define EXPORT
#endif
static uint64_t room[1200], vroom[700];
EXPORT unsigned char heard[8192][DV_VB];
EXPORT int count, loud;
void DV_Voice(const uint8_t *b)
{
	int16_t o[DV_FRAME];
	if (gDv.sealed) return;
	VOICE_Frame(b, o);
	for (unsigned i = 0; i < DV_FRAME; i++) loud += o[i] > 200;
	if (count < 8192) memcpy(heard[count++], b, DV_VB);
}
EXPORT int size(void) { return DV_VB; }
EXPORT void run(const int16_t *x, int n)
{
	gDvInvert = false; count = loud = 0;
	DV_Reset(room); VOICE_Reset(vroom);
	for (int i = 0; i + 32 <= n; i += 32) { DV_Push(x + i, 32); DV_Poll(); }
}
EXPORT void line(int r, char *b) { *b = 0; MODE_Line((unsigned)r, b); }
EXPORT int sealed(void) { return gDv.sealed; }
"""
stub = os.path.join(OUT, 'bench.c')
open(stub, 'w').write(BENCH)


def build(m, first, name, skip=()):
    d = os.path.join(APPS, m)
    dll = os.path.join(OUT, name + ('.dll' if os.name == 'nt' else '.so'))
    subprocess.run(['gcc', '-std=gnu11', '-O2', '-w', '-shared', '-fPIC', '-I', d, '-I', os.path.join(ROOT, 'src'), '-o', dll, first]
                   + [os.path.join(d, f) for f in sorted(os.listdir(d)) if f.endswith('.c') and f != m + '.c' and f not in skip], check=True, env=ENV)
    return ctypes.CDLL(dll)


def hear(L, x, n):                                # the voice frames' first n bits, and the screen
    L.run(x.ctypes.data_as(ctypes.c_void_p), len(x))
    size, k = L.size(), ctypes.c_int.in_dll(L, 'count').value
    b = np.array((ctypes.c_ubyte * size * 8192).in_dll(L, 'heard')[:k], np.uint8).reshape(k, size)
    t = []
    for r in range(1, 6):
        c = ctypes.create_string_buffer(64)
        L.line(r, c)
        t.append(c.value.decode('latin1'))
    return [tuple(v) for v in np.unpackbits(b, axis=1)[:, :n]], ' | '.join(t)


NAMES = {'ysf': ('FROM N0CALL', 'TO ALL', 'DOWN DOWNLINK', 'UP UPLINK'), 'dpmr': ('FROM 1234567', 'TO 0000042', 'CODE 31'),
         'dstar': ('FROM N0CALL/TEST', 'TO CQCQCQ', 'HELLO FROM THE BENCH'), 'm17': ('FROM N0CALL/P', 'TO @ALL')}
CASES = [('ysf', 'YSF V/D 2', 49, lambda r, late: ysf(20, r, 2, late)), ('ysf', 'YSF V/D 1', 49, lambda r, late: ysf(20, r, 0, late)),
         ('ysf', 'YSF VW', 88, lambda r, late: ysf(20, r, 3, late)), ('dpmr', 'DPMR', 49, lambda r, late: dpmr(14, r, late)),
         ('dstar', 'D-STAR', 49, lambda r, late: dstar(105, r, late)), ('m17', 'M17 3200', 64, lambda r, late: m17(50, r, late)),
         ('m17', 'M17 1600', 64, lambda r, late: m17(50, r, late, 7))]
LIB = {m: build(m, stub, m) for m in MODES}
for m, name, n, make in CASES:
    for late, snr, off, up in ((False, 25, 0, 1), (False, 13, 300 if m in ('ysf', 'm17') else 120, -1), (True, 16, -200 if m in ('ysf', 'm17') else -100, 1)):
        rng = np.random.default_rng(3)
        y, sent = make(rng, late)
        got, lines = hear(LIB[m], air(m, y, snr, rng, off, up), n)
        k = sum(tuple(d) in set(got) for d in sent)
        # joined late: the first frames are over before it is known what they are; VW and the header's names come only with a call's start
        want = [] if late and name == 'YSF VW' else NAMES[m]
        check(k >= (0.85 if late else 0.95) * len(sent) and all(w in lines for w in want),
              '%s%s, %d dB, %d Hz off%s: %d of %d voice frames bit for bit; %s' % (name, ' joined late' if late else '', snr, off, '' if up > 0 else ', upside down', k, len(sent), lines))
rng = np.random.default_rng(4)
for m, y in (('m17', m17(40, rng, False, 5 | 2 << 3)[0]), ('m17', m17(40, rng, True, 5 | 1 << 3)[0]), ('dpmr', dpmr(10, rng, version=3)[0])):
    got, lines = hear(LIB[m], air(m, y, 25, rng), 8)
    check(LIB[m].sealed() and not got, '%s, a call that is encrypted: said so, no sound; %s' % (m, lines))
noise = (np.random.default_rng(9).standard_normal(24000 * 60) * 3000).astype(np.int16)
for m in MODES:
    got, _ = hear(LIB[m], noise, 8)
    check(not got, '%s: a minute of noise makes no voice (%d frames)' % (m, len(got)))

# ---- the apps in the made-up radio of voice_app_host.py
V = open(os.path.join(HERE, 'voice_app_host.py')).read()
STUB = V[V.index("STUB = r'''") + 11:]
STUB = STUB[:STUB.index("'''")].replace('int %(v)s_Frame', 'void %(v)s_Frame').replace('pass(voice_ms); return 0; }', 'pass(voice_ms); }')
SECS = 6
for m, name, n, make in CASES:
    if name in ('YSF V/D 1', 'M17 1600'):
        continue
    first = os.path.join(OUT, m + '_app.c')
    open(first, 'w').write(STUB % {'app': m + '.c', 'v': 'VOICE', 'n': 8 if m != 'ysf' or n == 49 else 11})
    L = build(m, first, '%s_app%d' % (m, n), ('dvoice.c', 'codec2.c'))
    rng = np.random.default_rng(5)
    y, sent = {'ysf': lambda: ysf(SECS * 10, rng, 2 if n == 49 else 3), 'dpmr': lambda: dpmr(38, rng), 'dstar': lambda: dstar(SECS * 50, rng), 'm17': lambda: m17(SECS * 25, rng)}[m]()
    x = np.concatenate([air(m, y, 25, rng), (rng.standard_normal(24000) * 700).astype(np.int16)])
    size = n // 8
    want = [bytes(num(d[i:i + 8]) for i in range(0, 8 * size, 8)) for d in sent]
    end = len(x) // 24
    for turn, mute, mode in ((4, 0, True), (75, 0, True), (25, 700, True), (25, 0, False)):
        L.sim_new(turn, 9, mute)
        L.sim_signal(45000000, x.ctypes.data_as(ctypes.c_void_p), len(x))
        L.sim_squelch(400, end - 1000)
        L.sim_mode(45000000) if mode else L.sim_open(45000000, L.sim_menu())
        L.sim_run(end + 1200)
        o = (ctypes.c_uint32 * 8)()
        L.sim_state(o)
        frames, lost, dry, _, dac, _, _, hiss = o
        H = (ctypes.c_uint8 * 18 * 8192).in_dll(L, 'heard')
        got = {bytes(H[i][:size]) for i in range(min(frames, 8192))}
        k = sum(w in got for w in want)
        L.sim_end()
        check(k >= (0.95 if not mute else 0.6) * len(want) and not lost and dry <= (60 if turn > 60 else 20 if not mute else 900) and not dac and not (hiss and not mode),
              '%s %s, a turn %d ms%s: %d of %d voice frames made into sound, %d dropped, the speaker dry %d ms, off after the call: %s' %
              (name, 'as a mode' if mode else 'in the app', turn, ', the squelch mutes every %d ms' % mute if mute else '', k, len(want), lost, dry, not dac))
print('dv_host: %s' % ('%d failed' % bad if bad else 'all passed'))
sys.exit(bad > 0)
