#!/usr/bin/env python3
"""P25 Phase 2 (UV-5R-Mini-Apps, or UV5R_APPS: p25p2): a site made up here from published descriptions, two calls at once in their 12 slots,
scrambled, sent as phase steps through an FM receiver like the radio's (its filters as fitted to the wire's own noise), with noise, off
frequency and either way up. The voice frames of the one call asked for must come out bit for bit, none of the other's; an encrypted call
and noise stay silent. The pulse shape of a real site is not known here: three are tried. Not a real signal. python tests/p25p2_host.py"""
import ctypes, os, subprocess, sys
import numpy as np
from scipy.signal import butter, firwin, lfilter, oaconvolve
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
APPS = os.environ.get('UV5R_APPS') or os.path.join(os.path.dirname(ROOT), 'UV-5R-Mini-Apps')
D = os.path.join(APPS, 'p25p2')
if not os.path.isfile(os.path.join(D, 'p2rx.c')):
    print('p25p2_host: no p25p2 in the apps repo: skipped')
    sys.exit(0)
bad = 0


def check(ok, what):
    global bad
    bad += not ok
    print(('ok    ' if ok else 'FAIL  ') + what, flush=True)


for f in ('dv.h', 'dvrx.c', 'dvfec.c'):
    check(open(os.path.join(D, f), 'rb').read() == open(os.path.join(APPS, 'ysf', f), 'rb').read(), f + ' is the same as YSF\'s')

# ---- the voice frames as sent, from dmr_host.py: Phase 2 has the same ones
src = open(os.path.join(HERE, 'dmr_host.py'), encoding='utf8').read()
V = {}
exec('import numpy as np\n' + src[src.index('def bits_of'):src.index('def par(')] + src[src.index('# a voice frame as DSD'):src.index('def call(src')], V)
voice_frame, READ, bits_of = V['voice_frame'], V['READ'], V['bits_of']
WORD = {'4V': 0x00, '2V': 0x65, 'SACCH-S': 0x39, 'FACCH-S': 0x9A, 'SACCH-U': 0xC6, 'FACCH-U': 0xFF}
NET = (0xABCDE, 0x123, 0x2A5)


def register(wacn, sysid, nac):                              # x44 + x40 + x35 + x29 + x24 + x10 + 1, as a recurrence
    a = bits_of(wacn << 24 | sysid << 12 | nac, 44)
    while len(a) < 4320:
        n = len(a) - 44
        a.append(a[n] ^ a[n + 10] ^ a[n + 24] ^ a[n + 29] ^ a[n + 35] ^ a[n + 40])
    return a


def message(op, rng, tg=0, src_id=0, alg=0x80, fast=True):
    n = 18 if fast else 21
    m = [op << 5] + [0] * (n - 1)
    if op == 1:
        m[1:10] = [int(v) for v in rng.integers(0, 256, 9)]
        m[10] = alg
    if op in (1, 2):
        m[13:16], m[16:18] = src_id.to_bytes(3, 'big'), tg.to_bytes(2, 'big')
    b = [v for x in m for v in bits_of(x, 8)]
    r = b + [0] * 12
    for i in range(len(b)):
        if r[i]:
            for k, c in enumerate((1, 1, 0, 0, 0, 1, 0, 0, 1, 0, 1, 1, 1)):
                r[i + k] ^= c
    b += [v ^ 1 for v in r[-12:]]
    whole = [int(v) for v in rng.integers(0, 2, 320)]       # the check symbols are not read: anything
    at = [i for i in range(2, 318) if i not in (74, 75, 244, 245) and not (fast and 138 <= i < 180)]
    for i, v in zip(at, b):
        whole[i] = v
    return whole


def burst(kind, frames=(), ess=(), msg=None):
    b = list(msg) if msg else [0] * 320
    for at, f in zip((2, 76, 172, 246), frames):
        b[at:at + 72] = f
    if kind == '4V':
        b[148:172] = ess
    if kind == '2V':
        b[148:244], b[246:318] = ess[:96], ess[96:]
    w = bits_of(WORD[kind], 8)
    for i, at in enumerate((0, 74, 244, 318)):
        b[at:at + 2] = w[2 * i:2 * i + 2]
    return kind, b


def call(tg, src_id, supers, rng, alg=0x80):
    """bursts of one call, six a superframe -> (bursts, the 49 bits of every voice frame)"""
    out = [burst('FACCH-S', msg=message(1, rng, tg, src_id, alg)) for _ in range(2)]
    voice = []
    ess = bits_of(alg, 8) + [int(v) for v in rng.integers(0, 2, 88)]
    for k in range(supers):
        for i in range(5):
            f = [voice_frame(rng) for _ in range(4 if i < 4 else 2)]
            voice += [tuple(READ[tuple(x)]) if tuple(x) in READ else None for x in f]
            out.append(burst('4V', f, ess[24 * i:24 * i + 24]) if i < 4 else burst('2V', f, [int(v) for v in rng.integers(0, 2, 168)]))
        out.append(burst('SACCH-S', msg=message(4, rng, fast=False)))
    out += [burst('FACCH-S', msg=message(2, rng, tg, src_id)) for _ in range(2)]
    return out, voice


def site(one, two, rng, net=NET, start=0):
    """the bursts of the two calls in the slots -> dibits"""
    mix = register(*net)
    idle = lambda: burst('FACCH-U', msg=message(3, rng))
    q = [list(one), list(two)]
    sync = bits_of(0x575D57F7FF, 40)
    b, slot = [], start
    while q[0] or q[1]:
        c = slot & 1 if slot < 10 else 1 - (slot & 1)
        kind, x = q[c].pop(0) if q[c] else idle()
        if kind[-2:] != '-U':
            x = [v if i in (0, 1, 74, 75, 244, 245, 318, 319) else v ^ mix[20 + 360 * slot + i] for i, v in enumerate(x)]
        b += (sync if slot & 2 else [int(v) for v in rng.integers(0, 2, 40)]) + x
        slot = (slot + 1) % 12
    return b + sync


FS = 96000


def rrc(a, sps=16, n=12):
    t = np.arange(-n * sps, n * sps + 1) / sps + 1e-9
    h = (np.sin(np.pi * t * (1 - a)) + 4 * a * t * np.cos(np.pi * t * (1 + a))) / (np.pi * t * (1 - (4 * a * t) ** 2))
    return h / np.sqrt(np.sum(h * h))


SHAPE = {'wide': np.convolve(rrc(1.), rrc(1.)), 'middle': np.convolve(rrc(.5), rrc(.5)), 'half': rrc(.5)}


def air(b, snr, rng, shape='wide', off=0, up=1, lead=.3, amp=.45, ppm=0):
    """bits -> what the wire gives, 24000 a second; snr in 12.5 kHz"""
    step = np.array([{(0, 1): 3, (0, 0): 1, (1, 0): -1, (1, 1): -3}[b[i], b[i + 1]] for i in range(0, len(b), 2)])
    x = np.zeros(len(step) * 16, complex)
    x[::16] = np.exp(1j * np.cumsum(step) * np.pi / 4)
    z = oaconvolve(x, SHAPE[shape], 'same')
    z /= np.sqrt(np.mean(np.abs(z) ** 2))
    if ppm:
        t = np.arange(0, len(z) - 1, 1 + ppm * 1e-6)
        z = np.interp(t, np.arange(len(z)), z.real) + 1j * np.interp(t, np.arange(len(z)), z.imag)
    z = np.r_[np.zeros(int(lead * FS)), z * np.exp(2j * np.pi * off / FS * np.arange(len(z))), np.zeros(int(.2 * FS))]
    z = z + (rng.standard_normal(len(z)) + 1j * rng.standard_normal(len(z))) * np.sqrt(10 ** (-snr / 10) * FS / 12500 / 2)
    z = oaconvolve(z, firwin(385, 6250, fs=FS), 'same')
    d = np.angle(z[1:] * np.conj(z[:-1])) * FS / 2 / np.pi
    d = lfilter(*butter(1, 7000, fs=FS), d)
    return np.clip(np.round(up * amp * oaconvolve(d, firwin(129, 11000, fs=FS), 'same')[::4]), -32000, 32000).astype(np.int16)


BENCH = r"""
#include "p2.h"
#include <string.h>
#ifdef _WIN32
#define EXPORT __declspec(dllexport)
#else
#define EXPORT
#endif
static uint64_t room[(DV_ROOM + MODE_ROOM + 7u) / 8u];
EXPORT unsigned char heard[8192][DV_VB];
EXPORT unsigned nheard;
void P2_Control(const uint8_t *m, unsigned n) { (void)m; (void)n; }
void DV_Voice(const uint8_t *b) { if (nheard < 8192u) memcpy(heard[nheard++], b, DV_VB); }
EXPORT void go(unsigned w, unsigned s, unsigned n, unsigned slot, unsigned enc)
{
	nheard = 0; gDvInvert = false; P2_Tune(w, (uint16_t)s, (uint16_t)n, slot, enc != 0); DV_Reset(room);
}
EXPORT void feed(const int16_t *x, unsigned n) { while (n) { unsigned k = n < 240u ? n : 240u; DV_Push(x, k); DV_Poll(); x += k; n -= k; } }
EXPORT void state(unsigned *o)
{
	o[0] = gDv.syncs; o[1] = gDv.voice; o[2] = gDv.bad; o[3] = gDv.sealed; o[4] = gP2.tg; o[5] = gP2.src; o[6] = gP2.alg; o[7] = gP2.op;
	o[8] = gP2.slots; o[9] = gP2.macs; o[10] = gP2.badmacs; o[11] = gP2.placed;
}
"""
OUT = os.path.join(ROOT, 'build', 'host_p25p2' if __name__ == '__main__' else 'host_p25p2_app', str(sum(APPS.encode())))   # the two may run at once
os.makedirs(OUT, exist_ok=True)
if os.name == 'nt' and os.path.isdir('C:/msys64/mingw64/bin'):
    os.add_dll_directory('C:/msys64/mingw64/bin')
open(os.path.join(OUT, 'bench.c'), 'w').write(BENCH)
DLL = os.path.join(OUT, 'p2.dll' if os.name == 'nt' else 'p2.so')
subprocess.run(['gcc', '-std=gnu11', '-O2', '-Wall', '-Wextra', '-shared', '-fPIC', '-I', D, '-o', DLL, os.path.join(OUT, 'bench.c')] +
               [os.path.join(D, f) for f in ('p2rx.c', 'dvrx.c', 'dvfec.c', 'amend.c')], check=True,
               env=dict(os.environ, PATH=os.environ['PATH'] + os.pathsep + r'C:\msys64\mingw64\bin'))
L = ctypes.CDLL(DLL)
HEARD = (ctypes.c_ubyte * 21 * 8192).in_dll(L, 'heard')
KEYS = ('syncs', 'voice', 'lost', 'sealed', 'tg', 'src', 'alg', 'op', 'slots', 'macs', 'badmacs', 'placed')


def listen(x, slot=0, net=NET, enc=0):
    L.go(*net, slot, enc)
    L.feed(x.ctypes.data_as(ctypes.c_void_p), len(x))
    o = (ctypes.c_uint * 12)()
    L.state(o)
    n = ctypes.c_uint.in_dll(L, 'nheard').value
    got = [tuple(bits_of(int.from_bytes(bytes(HEARD[i][:7]), 'big') >> 7, 49)) for i in range(n)]
    return got, dict(zip(KEYS, o))


def right(got, sent):
    """how many of sent came, in order"""
    n = k = 0
    for g in got:
        for j in range(k, min(k + 60, len(sent))):
            if sent[j] == g:
                n, k = n + 1, j + 1
                break
    return n


if __name__ == '__main__':
    rng = np.random.default_rng(3)
    a, va = call(1001, 1234567, 8, rng)                      # 2.9 s
    c, vc = call(2002, 7654321, 8, rng)
    both = site(a, c, rng)
    check(len(va) == 144 and None not in va, 'the sender: 18 voice frames a superframe')
    for shape in SHAPE:
        for slot, sent, tg, who in ((0, va, 1001, 1234567), (1, vc, 2002, 7654321)):
            got, s = listen(air(both, 25, rng, shape), slot)
            n = right(got, sent)
            check(n >= 142 and len(got) <= 144 and s['tg'] == tg and s['src'] == who and s['alg'] == 0x80,
                  'the %s call of two, pulse %s: %d of 144 voice frames right, %d played, talkgroup %d' % (('first', 'second')[slot], shape, n, len(got), s['tg']))
    for what, kw in (('300 Hz off', dict(off=300)), ('800 Hz off', dict(off=-800)), ('upside down', dict(up=-1)), ('quiet', dict(amp=.1)), ('its clock 30 ppm off', dict(ppm=30))):
        got, s = listen(air(both, 25, rng, **kw), 1)
        n = right(got, vc)
        check(n >= 140, '%s: %d of 144' % (what, n))
    for k in range(1, 12, 2):                                # tuned to in the middle: any slot first
        got, s = listen(air(site(a, c, rng, start=k)[360 * k // 3 & ~1:], 25, rng), 0)
        n = right(got, va)
        check(n >= 130, 'beginning in slot %d: %d of 144' % (k, n))
    got, s = listen(air(site(a[9:], c[9:], rng, start=5), 25, rng), 0)
    n = right(got, va)
    check(n >= 100, 'joined after the call began, no message said it: %d of %d' % (n, 144 - 26))
    e, _ = call(3003, 5, 8, rng, alg=0x84)
    calm = [burst('FACCH-U', msg=message(3, rng)) for _ in range(6)]
    got, s = listen(air(site(calm + e, calm + c, rng), 25, rng), 0)
    check(not got and s['sealed'] and s['alg'] == 0x84, 'encrypted, said at its beginning: %d frames played' % len(got))
    got, s = listen(air(site(e[2:], c, rng), 25, rng), 0)
    check(len(got) <= 40 and s['sealed'], 'encrypted, joined late: %d of 144 frames played before it was known' % len(got))
    got, s = listen(air(both, 25, rng), 0, net=(0xABCDE, 0x123, 0x2A6))
    check(not got and not s['placed'], 'another site\'s code: nothing played (%d)' % len(got))
    got, s = listen((rng.standard_normal(24000 * 60) * 3000).astype(np.int16), 0)
    check(not got and not s['macs'], '60 s of noise: %d syncs, %d frames played' % (s['syncs'], len(got)))
    extra = 0
    for k in range(30):                                      # the end of a call, many times over
        got, s = listen(air(site(a[-12:], c[-12:], rng, start=k % 12), 14 + k % 12, rng), k & 1)
        extra += max(0, len(got) - 36)
    check(extra == 0, 'after 30 calls ended: %d frames of noise played' % extra)
    for snr in (18, 16, 14, 12, 10):
        r = []
        for shape in SHAPE:
            got, s = listen(air(both, snr, rng, shape), 0)
            r.append('%s %d (messages %d, wrong %d)' % (shape, right(got, va), s['macs'], s['badmacs']))
        print('      %d dB in 12.5 kHz, of 144 frames wholly right: %s' % (snr, ', '.join(r)))
    print('p25p2_host: ' + ('all passed' if not bad else '%d FAILED' % bad))
    sys.exit(bad != 0)
