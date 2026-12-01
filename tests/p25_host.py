#!/usr/bin/env python3
"""The P25 control channel decoder of the TRUNK app (UV-5R-Mini-Apps/trunk/p25.c, or UV5R_APPS) on the PC. Control channel frames are
made here from the published description (both bits of every symbol, NID, status symbols, interleaving, the code, the CRC), sent as
four levels, and only the signs are given to the decoder: all of it in every bit order and either way up, then with noise, with the
receiver off frequency, with bits lost; nothing must come out of noise.   python tests/p25_host.py"""
import ctypes, os, random, subprocess, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
APPS = os.environ.get('UV5R_APPS') or os.path.join(os.path.dirname(ROOT), 'UV-5R-Mini-Apps')
OUT = os.path.join(ROOT, 'build', 'host')
os.makedirs(OUT, exist_ok=True)
dll = os.path.join(OUT, 'p25.dll' if os.name == 'nt' else 'p25.so')
subprocess.run(['gcc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-shared', '-fPIC', '-o', dll, os.path.join(APPS, 'trunk', 'p25.c')], check=True)
L = ctypes.CDLL(dll)
U8, U16, U32, B = ctypes.c_uint8, ctypes.c_uint16, ctypes.c_uint32, ctypes.c_bool


class Call(ctypes.Structure):
    _fields_ = [('tg', U16), ('opts', U8), ('known', B), ('src', U32), ('freq', U32), ('at', U32)]


class State(ctypes.Structure):
    _fields_ = [('wacn', U32), ('cc', U32), ('sys', U16), ('rfss', U8), ('site', U8)] + \
               [(n, U16) for n in ('syncs', 'good', 'fixed', 'again', 'bad', 'other')] + [('at', U32), ('call', Call * 8), ('news', B)]


S = State.in_dll(L, 'gP25')
bad = 0


def check(ok, what):
    global bad
    bad += not ok
    print(('ok    ' if ok else 'FAIL  ') + what)


def crc(d):
    c = 0
    for x in d:
        c ^= x << 8
        for _ in range(8):
            c = (c << 1 ^ 0x1021 if c & 0x8000 else c << 1) & 0xFFFF
    return c ^ 0xFFFF


# the reference's own test vector (p25.rs, MIT)
check(crc([0xB9, 1, 0xF0, 0x0F, 0xAA, 0x55, 0, 0xFF, 0xCC, 0x33]) == 0x743C, 'the CRC, as a published test has it')


def tsbk(op, args, last, mfid=0):
    m = bytes([last << 7 | op, mfid]) + bytes(args)
    assert len(m) == 10
    return m + crc(m).to_bytes(2, 'big')


CODE = [[0x2, 0xC, 0x1, 0xF], [0xE, 0x0, 0xD, 0x3], [0x9, 0x7, 0xA, 0x4], [0x5, 0xB, 0x6, 0x8]]
check(all(sorted((c >> 3) << 1 | c >> 1 & 1 for c in row) == [0, 1, 2, 3] for row in CODE), "in every state the signs alone tell the code's four ways apart")


def coded(m):
    d = [m[i >> 2] >> (6 - 2 * (i & 3)) & 3 for i in range(48)] + [0]
    st, pairs = 0, []
    for x in d:
        c = CODE[st][x]
        pairs.append((c >> 2, c & 3))
        st = x
    order = [i for k in range(4) for i in range(k, 49, 4)]
    return [x for i in order for x in pairs[i]]


SYNC = [0x5575F5FF77FF >> (46 - 2 * i) & 3 for i in range(24)]


def frame(msgs, rnd):
    d = SYNC + [rnd.randrange(4) for _ in range(32)]
    for m in msgs:
        d += coded(m)
    out, k = [], 0
    while k < len(d) or len(out) % 36:
        out.append(rnd.randrange(4) if len(out) % 36 == 35 else d[k] if k < len(d) else 0)
        if len(out) % 36:
            k += 1
    return out


LEVEL = {1: 3, 0: 1, 2: -1, 3: -3}


def b(v, n): return list(v.to_bytes(n, 'big'))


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


def stream(frames, rnd, msgs=None):
    out = []
    for i in range(frames):
        out += frame([[IDEN, NET, GRANT], [RFSS, UPD, OTHER], [MOT, IDVU, TDMA]][i % 3] if msgs is None else msgs, rnd)
    return out


def feed(signs, order=0, inv=False, now=1000):
    for i in range(0, len(signs) - 15, 16):
        w = 0
        for j in range(16):
            at = 15 - j
            at ^= 8 if order & 1 else 0
            at ^= 7 if order & 2 else 0
            w |= (signs[i + j] ^ inv) << at
        L.P25_Word(w, now)


def signs(dibits): return [d >> 1 for d in dibits]


rnd = random.Random(1)
for order in range(4):
    for inv in (False, True):
        L.P25_Reset()
        lead = [rnd.randrange(2) for _ in range(rnd.randrange(16, 200))]
        feed(lead + signs(stream(12, rnd)) + [0] * 32, order, inv)
        calls = {c.tg: c for c in S.call if c.tg}
        ok = (S.good, S.bad, S.fixed) == (36, 0, 0) and S.wacn == 0xABCDE and S.sys == 0x123 and (S.rfss, S.site) == (1, 9) and S.cc == 85102500
        ok &= sorted(calls) == [1001, 1002, 1003, 1004]
        ok &= calls[1001].freq == 85103750 and calls[1001].src == 1234567 and calls[1001].opts == 0x44 and calls[1002].freq == 85105000 and not calls[1002].known
        ok &= calls[1003].freq == 85106250 and calls[1004].src == 777 and calls[1004].freq == 85107500
        check(ok, 'order %d, %s: 36 of 36 blocks, the system, the site and four calls' % (order, 'inverted' if inv else 'upright'))
L.P25_Reset()
feed(signs(stream(1, rnd, [TDMA, tsbk(0x00, [0] + b(0x3005, 2) + b(9, 2) + b(5, 3), 0), GRANT])) + [0] * 32)
check(S.call[0].tg == 1001 and S.call[0].freq == 0 and S.call[1].freq == (851006250 + 2 * 12500) // 10, 'two-slot channels; a band not heard of yet: no frequency')


# with noise: the levels, a receiver off by some Hz (the deviation is 600 and 1800 Hz), the sign of it
def noisy(dibits, snr_db, off=0.0):
    sd = (5 ** 0.5) / 10 ** (snr_db / 20)
    return [1 if LEVEL[d] + off / 600 + rnd.gauss(0, sd) < 0 else 0 for d in dibits]


def rate(snr, off=0, n=90):
    L.P25_Reset()
    feed(noisy(stream(n, rnd), snr, off) + [0] * 32)
    return (S.good + S.fixed + S.again) / (3 * n), S.good / (3 * n)


last = 0
for snr in (11, 13, 14, 15, 16, 18, 20):
    r, g = rate(snr)
    print('      signal to noise %2d dB: %3.0f %% of the blocks, %3.0f %% without help' % (snr, 100 * r, 100 * g))
check(rate(18)[0] > .95 and rate(16)[0] > .7, 'most blocks from 16 dB, nearly all from 18 dB')
for off in (200, 300, 400, 500):
    print('      20 dB, off by %d Hz: %3.0f %%' % (off, 100 * rate(20, off)[0]))
check(rate(20, 200)[0] > .9 and rate(20, -200)[0] > .9, '200 Hz off frequency is still good at 20 dB')
st = signs(stream(30, rnd))
cut = st[:1000] + st[1011:5000] + [0] * 40 + st[5000:]
L.P25_Reset()
feed(cut + [0] * 32)
check(S.good >= 80, 'bits lost and bits too many: found again (%d of 90)' % S.good)
L.P25_Reset()
feed([rnd.randrange(2) for _ in range(4800 * 300)])
check(not S.good and not S.sys and not any(c.tg for c in S.call), 'five minutes of noise: nothing (%d syncs, %d blocks tried)' % (S.syncs, S.bad))
L.P25_Reset()
feed(signs(stream(6, rnd)) + [0] * 32)
L.P25_Gap()
g, f = S.good, S.fixed
feed([rnd.randrange(2) for _ in range(4800 * 300)])
check(S.good == g and S.fixed - f <= 1, 'and nothing when it knew the bit order (%d)' % (S.fixed - f))
L.P25_Reset()
feed(signs(stream(6, rnd)) + [0] * 32)
g = S.again
hit = signs(stream(30, rnd, [RFSS, UPD, OTHER]))
for k in range(0, len(hit), 60):
    hit[k] ^= 1
feed(hit)
check(S.again - g > 50, 'repeated messages with one bit in sixty wrong: known again (%d)' % (S.again - g))

# the app, with a stand-in receiver: the control channel 600 Hz off, so that it has to look for it; then the calls on the screen
air = os.path.join(OUT, 'p25_air.bin')
st = signs(stream(60, rnd))
open(air, 'wb').write(bytes(sum(st[i + j] << (7 - j) for j in range(8)) for i in range(0, len(st) // 16 * 16, 8)))
exe = os.path.join(OUT, 'trunk.exe')
SRC, T = os.path.join(ROOT, 'src'), os.path.join(ROOT, 'tests')
app = os.path.join(APPS, 'trunk')
subprocess.run(['gcc', '-std=c11', '-O1', '-Wall', '-Wno-attributes', '-DAPPFILE="%s"' % os.path.join(app, 'trunk.c').replace(os.sep, '/'), '-I', app, '-I', T,
                '-I', os.path.join(T, 'stubs'), '-I', SRC, '-o', exe, os.path.join(T, 'extra_preview.c'), os.path.join(app, 'p25.c')] +
               [os.path.join(SRC, f) for f in ('ui/helper.c', 'ui/font.c', 'ui/icons.c', 'ui/status.c', 'ui/textentry.c', 'driver/crypt.c', 'ui/screen_apps.c', 'radio/morse.c')], check=True)
UI = os.path.join(ROOT, 'build', 'ui')
os.makedirs(UI, exist_ok=True)


def app_run(name, f, *keys):
    p = os.path.join(UI, name + '.ppm')
    r = subprocess.run([exe, p] + list(keys), env=dict(os.environ, EXTRA_FSK='%d %s' % (f, air)), stdout=subprocess.PIPE, text=True)
    check(r.returncode == 0 and 'on_air 0' in r.stdout and 'txs 0' in r.stdout, name + ': ' + r.stdout.strip())
    return open(p, 'rb').read(), r.stdout


TUNE = ['8', '5', '1', '5', 'MENU']
app_run('trunk_search', 0, *TUNE, '500t')
app_run('trunk_locked', 85150060, *TUNE, '6000t')
# follow: the next new call is tuned to
_, out = app_run('trunk_follow', 85150000, 'AB', *TUNE, '300t')
check(any('heard %d ' % f in out for f in (85103750, 85105000, 85106250, 85107500)), 'A/B: a call is tuned to')
print('FAILED' if bad else 'ALL OK')
sys.exit(bad != 0)
