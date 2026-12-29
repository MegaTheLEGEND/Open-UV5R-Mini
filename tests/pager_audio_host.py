#!/usr/bin/env python3
"""PAGER's decoder (UV-5R-Mini-Apps, or UV5R_APPS) on receive audio: made-up POCSAG and FLEX transmissions through an FM channel with noise, as the
wire gives them and as the internal input does (a 117 Hz high-pass, undone by the real bass() of src/driver/wire.c). The FLEX sender here is
written from the published format (sync 1 = 32 bits of 10, A1, 0x5555, A1 inverted), not from the decoder: a decoder that has the bits upside down
fails here. No real FLEX signal has been tried.   python tests/pager_audio_host.py"""
import ctypes, os, re, shutil, subprocess, sys
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE)
APPS = os.environ.get('UV5R_APPS') or os.path.join(os.path.dirname(ROOT), 'UV-5R-Mini-Apps')
SRC = os.path.join(APPS, 'pager-decoder'); OUT = os.path.join(ROOT, 'build', 'host_pager')
if not os.path.exists(os.path.join(SRC, 'pager-decoder.hpp')) or 'flex_long' not in open(os.path.join(SRC, 'pager-decoder.hpp'), encoding='utf8').read():
    print('pager_audio_host: skipped (no apps checkout with PAGER 1.0)'); sys.exit(0)
os.makedirs(OUT, exist_ok=True)
wire = open(os.path.join(ROOT, 'src', 'driver', 'wire.c'), encoding='utf8').read()
m = re.search(r'static int16_t bass\(int16_t in\)\n\{.*?\n\}\n', wire, re.S)
bass = m.group(0) if m else 'static int16_t bass(int16_t in) { return in; }'
open(os.path.join(OUT, 'audio.cpp'), 'w').write('''#include <stdio.h>
#include "pager-decoder.hpp"
#ifdef _WIN32
#define X extern "C" __declspec(dllexport)
#else
#define X extern "C"
#endif
static int32_t s_rest, s_x1, s_y; static uint32_t s_count;
''' + bass + '''
static Pager P; static char out[1 << 16];
X const char *hear(const int16_t *x, int n, int internal, int poc, int flex) {
	char *o = out; uint32_t seen = 0; int16_t b[96]; *o = 0; P.init(); P.internal = internal; s_count = 0;
	for (int i = 0; i + 96 <= n; i += 96) {
		for (int k = 0; k < 96; k++) { b[k] = internal ? bass(x[i + k]) : x[i + k]; s_count++; }
		P.feed(b, 96);
		if (i / 96 % 3 != 2) continue;
		P.poll(poc, flex, 0);
		for (int j = (int)(P.seq - seen > 8 ? 8 : P.seq - seen) - 1; j >= 0; j--) { PagerPage &g = P.page[j]; o += sprintf(o, "%u|%d|%d|%d|%s\\n", g.cap, g.proto, g.rate, g.kind, g.text); }
		seen = P.seq;
	}
	return out;
}
X int dropped(void) { return (int)P.dropped; }
''')
ext = '.dll' if os.name == 'nt' else '.so'; lib = os.path.join(OUT, 'audio%d%s' % (os.getpid(), ext))
env = dict(os.environ)
if os.name == 'nt' and os.path.isdir('C:/msys64/mingw64/bin'):
    os.add_dll_directory('C:/msys64/mingw64/bin'); env['PATH'] = 'C:/msys64/mingw64/bin;' + env['PATH']
subprocess.run([shutil.which('g++', path=env['PATH']), '-O2', '-Wall', '-Wextra', '-shared', '-fPIC', '-I', SRC, '-o', lib, os.path.join(OUT, 'audio.cpp')], check=True, env=env)
L = ctypes.CDLL(lib); L.hear.restype = ctypes.c_char_p
rng = np.random.default_rng(11); bad = 0
def check(ok, what):
    global bad; bad += not ok; print(('ok    ' if ok else 'FAIL  ') + what)
def lp(n, fc, fs):
    t = np.arange(n) - (n - 1) / 2; h = np.sinc(2 * fc / fs * t) * np.hamming(n); return h / h.sum()
def filt(h, x): N = len(x) + len(h); return np.fft.ifft(np.fft.fft(h, N) * np.fft.fft(x, N))[:len(x)]
FS = 96000
def on_air(levels, snr, inv=False, off=0, ppm=0):            # [(deviation in Hz per symbol, symbols a second)] -> 24 000 samples a second
    parts = [np.repeat(0., FS)]
    for lv, baud in levels:
        n = int(len(lv) * FS / baud / (1 + ppm * 1e-6)); parts.append(np.asarray(lv, float)[np.minimum((np.arange(n) * baud * (1 + ppm * 1e-6) / FS).astype(int), len(lv) - 1)])
    parts.append(np.repeat(0., FS // 5)); s = np.concatenate(parts); on = np.ones(len(s)); on[:FS] = 0; on[-FS // 5:] = 0
    s = filt(lp(65, 3200, FS), s).real * (-1 if inv else 1); z = np.exp(2j * np.pi * np.cumsum(s + off) / FS) * on
    z = z + (rng.normal(size=len(z)) + 1j * rng.normal(size=len(z))) * np.sqrt(.5 * FS / 12500 / 10 ** (snr / 10)); z = filt(lp(129, 6500, FS), z)
    d = np.angle(z[1:] * np.conj(z[:-1])) * FS / 2 / np.pi; return filt(lp(65, 5000, FS), d).real[::4] * 3000 / 4500
def hear(x, internal, poc=1, flex=1):
    if internal:
        a = np.exp(-2 * np.pi * 117 / 24000); n = len(x); h = np.r_[1., -(1 - a) * a ** np.arange(4000)]; x = filt(h, x).real * 80 / 128
    x = np.clip(np.round(x - 40), -32768, 32767).astype(np.int16)
    return [tuple(l.split('|')) for l in L.hear(x.ctypes.data_as(ctypes.c_void_p), len(x), internal, poc, flex).decode('latin1').split('\n')[:-1]]
def bch(d):                                                  # 21 bits, the highest first on the air -> 31
    r = d << 10
    for i in range(30, 9, -1):
        if r >> i & 1: r ^= 0x769 << (i - 10)
    return d << 10 | r
rev = lambda v, n: int(format(v, '0%db' % n)[::-1], 2)
def letters(t): return [ord(c) >> i & 1 for c in t for i in range(7)]
def pocsag(cap, func, text):
    b = letters(text); b += [0] * (-len(b) % 20); W = [0x7A89C197] * (2 * (cap & 7))
    for d in [(cap >> 3) << 2 | func] + [1 << 20 | int(''.join(map(str, b[i:i + 20])), 2) for i in range(0, len(b), 20)]:
        w = bch(d) << 1; W.append(w | bin(w).count('1') & 1)
    W += [0x7A89C197] * (1 + (-len(W) - 1) % 16); s = '10' * 288
    for i in range(0, len(W), 16): s += ''.join(format(w, '032b') for w in [0x7CD215D8] + W[i:i + 16])
    return [-4500 if c == '1' else 4500 for c in s]
# ---- FLEX: a word is sent lowest bit first: 21 bits, 10 of check, a parity bit
def fword(d): w = rev(bch(rev(d, 21)), 31); return w | (bin(w).count('1') & 1) << 31
def fsum(d, low):                                            # the checksum nibble that makes the nibbles' sum 0xF
    return d & ~0xF | (0xF - (sum(d >> k & 0xF for k in range(low, 20, 4)) + (d >> 20 & 1)) & 0xF)
def falpha(text):
    b = [0] * 7 + letters(text); b += [1, 1, 0, 0, 0, 0, 0] * (-(len(b) // 7) % 3)
    return [3 << 11] + [sum(v << k for k, v in enumerate(b[i:i + 21])) for i in range(0, len(b), 21)]
def fnum(t, skip):
    b = [0] * skip + [('0123456789xU -][' .index(c) if c != ' ' else 10) >> i & 1 for c in t for i in range(4)]
    while len(b) % 21: b += [0, 0, 1, 1]; b = b[:len(b) - len(b) % 21] if len(b) % 21 and len(b) // 21 > (len(b) - 4) // 21 else b
    return [sum(v << k for k, v in enumerate(b[i:i + 21])) for i in range(0, len(b), 21)]
def phase(pages):                                            # [(address words, type, message words)] -> 88 words
    adr = [a for p in pages for a in p[0]]; vo = 1 + len(adr); at = vo + len(adr); vec, msg = [], []
    for a, typ, w in pages:
        if typ == 2: vec.append(2 << 4 | w); continue
        body = w[1:] if len(a) == 2 else w; n = len(w) if typ == 5 else len(w) - 1 | 0xA << 3   # numeric: 3 bits, and a checksum above
        vec += [typ << 4 | (at + len(msg)) << 7 | n << 14] + ([w[0]] if len(a) == 2 else []); msg += body
    W = [fsum(vo << 10, 4)] + adr + vec + msg; assert len(W) <= 88
    return [fword(w) for w in W] + [0xFFFFFFFF if k & 1 else 0 for k in range(88 - len(W))]
MODES = {(1600, 2): 0x78F3, (1600, 4): 0x4F97, (3200, 2): 0x84E7, (3200, 4): 0x215F}   # A1's first half
def flex(baud, lv, pages):                                   # pages: by phase, A B C D
    a1 = MODES[baud, lv] << 16 | 0x5939; head = '10' * 16 + format(a1, '032b') + '01' * 8 + format(a1 ^ 0xFFFFFFFF, '032b')
    head += format(fword(fsum(3 << 4 | 77 << 8, 4)), '032b')[::-1]
    ph = [phase(p) if p else [0xFFFFFFFF if k & 1 else 0 for k in range(88)] for p in pages]
    order = [[w[8 * b + k] >> i & 1 for b in range(11) for i in range(32) for k in range(8)] for w in ph]
    if lv == 2: s = order[0] if baud == 1600 else [v for ac in zip(order[0], order[2]) for v in ac]; dev = [4800 if v else -4800 for v in s]
    else:
        q = list(zip(order[0], order[1])) if baud == 1600 else [v for a, b, c, d in zip(*order) for v in ((a, b), (c, d))]
        dev = [{(0, 0): -4800, (0, 1): -1600, (1, 1): 1600, (1, 0): 4800}[v] for v in q]
    return [([4800 if c == '1' else -4800 for c in head], 1600), ([4800, -4800] * (baud // 80), baud), (dev, baud)]
# ---- POCSAG
for baud in (512, 1200, 2400):
    for internal in (0, 1):
        n = 0
        for k in range(6):
            cap = int(rng.integers(8, 1 << 21)); t = 'CALL ROOM %d NOW PLEASE, IT IS THE SECOND TIME WE ASK %d' % (k, cap)
            n += (str(cap), '0', str(baud), '0', t) in hear(on_air([(pocsag(cap, 3, t), baud)], 9, k & 1, (-1) ** k * 400, (k % 3 - 1) * 30), internal)
        check(n >= 5, 'POCSAG %d, %s: %d of 6 pages at 9 dB' % (baud, ('the wire', 'the internal input')[internal], n))
# ---- FLEX
T = 'FLEX TEST PAGE %s: PUMP 12 IS ON AGAIN'
for (baud, lv) in MODES:
    for internal in (0, 1):
        n = 0; want = 0
        for k in range(4):
            used = [0] + ([1] if lv == 4 else []) + ([2] if baud == 3200 else []) + ([3] if (baud, lv) == (3200, 4) else []); pages = [[], [], [], []]; say = []
            for p in used:
                cap = int(rng.integers(1, 1933312)); t = T % 'ABCD'[p]; pages[p] = [([cap + 0x8000], 5, falpha(t)), ([cap + 0x8001], 3, fnum('5551200', 2)), ([cap + 0x8002], 2, 1 << 7)][:2 if len(used) == 4 else 3]   # the app keeps eight
                rate = str(baud * lv // 2); say += [(str(cap), '1', rate, '0', t), (str(cap + 1), '1', rate, '1', '5551200'), (str(cap + 2), '1', rate, '2', '')][:2 if len(used) == 4 else 3]
            got = hear(on_air(flex(baud, lv, pages), 13 if lv == 4 else 9, k & 1, (-1) ** k * 200, (k % 3 - 1) * 20), internal)
            n += sum(s in got for s in say); want += len(say)
        check(n >= .9 * want, 'FLEX %d symbols/s, %d levels, %s: %d of %d pages' % (baud, lv, ('the wire', 'the internal input')[internal], n, want))
long_ = [0x1234, 0x1FFFFF - 5]
got = hear(on_air(flex(1600, 2, [[(long_, 5, falpha('A LONG ADDRESS')), (long_, 7, fnum('911', 10)), ([0x8000 + 99], 2, 4 << 9 | 0 << 13 | 9 << 17)], [], [], []]), 25), 1)
cap = str(0x1234 + 5 * 32768 + 2068480)
check(got == [(cap, '1', '1600', '0', 'A LONG ADDRESS'), (cap, '1', '1600', '1', '911'), ('99', '1', '1600', '1', '409')], 'a long address, a numbered page, a short one: %s' % got)
two = on_air([(pocsag(1234567, 3, 'FIRST'), 1200)], 15), on_air(flex(3200, 4, [[([0x8000 + 77], 5, falpha('SECOND'))], [], [], []]), 22), on_air([(pocsag(7654, 3, 'THIRD'), 512)], 15)
check([g[4] for g in hear(np.concatenate(two), 1)] == ['FIRST', 'SECOND', 'THIRD'], 'POCSAG 1200, FLEX 6400 and POCSAG 512 after one another, nothing set')
noise = [len(hear(rng.normal(size=24000 * 600) * 3000, i)) for i in (0, 1)]     # noise makes a sync word every minute or two
check(noise == [0, 0], '10 minutes of noise on each input: %s pages' % noise)
print('pager_audio_host: %s' % ('%d failed' % bad if bad else 'all passed'))
sys.exit(bad > 0)
