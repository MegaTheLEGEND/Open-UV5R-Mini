#!/usr/bin/env python3
"""The M17-E and DPMR-E apps (UV-5R-Mini-Apps, or UV5R_APPS) in voice_app_host.py's made-up radio: calls as dv_host.py makes them, their voice encrypted
here (AES by OpenSSL, the scramblers by registers written from their descriptions). With the key every voice frame must come out as it was; without
it, or with another, nothing of the call. The calls follow our reading of the published descriptions: no radio's own was at hand.
    python tests/dve_app_host.py [m17e|dpmre]"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
os.environ.setdefault('UV5R_APPS', os.path.join(os.path.dirname(os.path.dirname(HERE)), 'UV-5R-Mini-Apps'))
if not os.path.isdir(os.path.join(os.environ['UV5R_APPS'], 'm17e')):
    print('dve_app_host: skipped, no m17e in ' + os.environ['UV5R_APPS'])
    sys.exit(0)
try:
    from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
except ImportError:
    print('dve_app_host: skipped, needs the Python package cryptography')
    sys.exit(0)
src = open(os.path.join(HERE, 'voice_app_host.py'), encoding='utf8').read()
exec(src[:src.index("\nL = build('p25'")])
exec(open(os.path.join(HERE, 'e_common.py'), encoding='utf8').read())
STUB = STUB.replace('int %(v)s_Frame', 'void %(v)s_Frame').replace('pass(voice_ms); return 0; }', 'pass(voice_ms); }')
src = open(os.path.join(HERE, 'dv_host.py'), encoding='utf8').read()
D = {'__file__': os.path.join(HERE, 'dv_host.py'), '__name__': 'dv'}
part = src[:src.index('# ---- the files the four share')]
for a, b in (("+ bytes(14), 0xFFFF", "+ META, 0xFFFF"), ("(2, 'big') + bytes(v)))", "(2, 'big') + CRYPT(f, bytes(v))))")):
    assert part.count(a) == 1, a
    part = part.replace(a, b)
exec(part, D)
F0 = 45000000


def register(key, taps, n, count):                           # M17's: n bits, the new bit out and in at the bottom
    r, out = [key >> (n - 1 - i) & 1 for i in range(n)], []
    for _ in range(count):
        b = sum(r[n - t] for t in taps) & 1
        r = r[1:] + [b]
        out.append(b)
    return out


def scrambler(key, n):                                       # dPMR's: 15 bits, the lowest out, it and the next one in at the top
    r, out = [key >> i & 1 for i in range(15)], []
    for _ in range(n):
        out.append(r[0])
        r = r[1:] + [r[0] ^ r[1]]
    return out


def got():
    H, n = (ctypes.c_uint8 * 18 * 8192).in_dll(L, 'heard'), state(L)['frames']
    return [bytes(H[i][:SIZE - 1]) + bytes([H[i][SIZE - 1] & LAST]) for i in range(min(n, 8192))]


def hear(x, keys, turn=10, mode=False):
    fresh()
    for k in range(2 if mode else 1):                        # as the mode: the keys put in and kept before
        L.sim_new(turn, 9, 0)
        signal(L, F0, x)
        if k:
            L.sim_squelch(300, len(x) // 24 - 300)
            L.sim_mode(F0)
        else:
            L.sim_open(F0, -1)
            for alg, key in keys:
                assert cmd('k+ %X 0 %s' % (alg, key.hex())) == ['@kept'], alg
            if mode:
                L.sim_tick(3000)
                L.sim_end()
                continue
            L.sim_press(L.sim_menu())
        L.sim_run(len(x) // 24 - 10)
    f, s = got(), state(L)
    s['seal'] = L.sim_seal()
    L.sim_end()
    return f, s


def result(name, x, plain, alg, key, wrong, least=.97):
    f, s = hear(x, [(alg, key)])
    f1, s1 = hear(x, [])
    f2, s2 = hear(x, [(alg, wrong)])
    a = count(plain, f)
    check(a >= least * len(plain) and len(f) - a <= 3 and not f1 and s1['seal'] == 3 and count(plain, f2) <= 1,
          '%s: %d of %d voice frames as before the encryption, %d wrong; without the key %d played, with a wrong one %d right' % (name, a, len(plain), len(f) - a, len(f1), count(plain, f2)))


tail = lambda rng: (rng.standard_normal(14400) * 700).astype(np.int16)
only = sys.argv[1:]
rng = np.random.default_rng(31)
if not only or 'm17e' in only:
    L = build('m17e', 'VOICE', 8, ('m17rx.c', 'dvrx.c', 'dvfec.c', 'cipher.c'))
    lines(L)
    SIZE, LAST = 8, 0xFF

    def m17(n, alg=0, key=b'', late=False, kind=5, first=0):
        """kind: the TYPE word's low bits, the encryption put in here"""
        sub = {0: 0, 0x11: 0, 0x12: 1, 0x13: 2, 0x89: 0, 0x88: 1, 0x84: 2}[alg]
        D['META'] = rng.bytes(14) if alg > 0x80 else bytes(14)

        def crypt(f, b):
            if not alg:
                return b
            if alg > 0x80:
                e = Cipher(algorithms.AES(key), modes.CTR(D['META'] + f.to_bytes(2, 'big'))).encryptor()
                return e.update(b)
            nb = 8 * len(key)
            ks = STREAM.setdefault((alg, key), register(int.from_bytes(key, 'big'), {8: (8, 6, 5, 4), 16: (16, 15, 13, 4), 24: (24, 23, 22, 17)}[nb], nb, 128 * 200))
            return bytes(x ^ y for x, y in zip(b, PACK(ks[128 * f:128 * f + 128])))
        D['CRYPT'] = crypt
        y, sent = D['m17'](n, rng, late, kind | (0 if not alg else 2 << 3 if alg > 0x80 else 1 << 3) | sub << 5)
        return y, [PACK(s) for s in sent]
    STREAM = {}
    for alg, n in ((0x11, 1), (0x12, 2), (0x13, 3), (0x89, 16), (0x88, 24), (0x84, 32)):
        key, wrong = rng.bytes(n - 1) + b'\x5A', rng.bytes(n - 1) + b'\x5B'
        y, plain = m17(75, alg, key)
        result('M17 ' + {0x11: 'scrambler 8', 0x12: 'scrambler 16', 0x13: 'scrambler 24', 0x89: 'AES-128', 0x88: 'AES-192', 0x84: 'AES-256'}[alg], D['air']('m17', y, 25, rng), plain, alg, key, wrong)
    A, S = rng.bytes(32), rng.bytes(3)
    K = [(0x84, A), (0x13, S)]
    for name, alg, key in (('AES-256', 0x84, A), ('scrambler 24', 0x13, S), ('clear', 0, b'')):
        y, plain = m17(75, alg, key, late=True)
        f, s = hear(D['air']('m17', y[400:], 25, rng), K)
        check(count(plain, f) >= 125 and len(f) - count(plain, f) <= 2, 'come in late, no setup heard, %s: %d of 150, %d wrong' % (name, count(plain, f), len(f) - count(plain, f)))
        y, plain = m17(50, alg, key, kind=7)
        f, s = hear(D['air']('m17', y, 25, rng), K)
        check(count(plain, f) >= 98, 'voice and data at 1600 bit/s, %s: %d of 100' % (name, count(plain, f)))
        y, plain = m17(75, alg, key)
        f, s = hear(D['air']('m17', y, 13, rng, 300, -1), K)
        check(count(plain, f) >= 135, '13 dB, 300 Hz off, upside down, %s: %d of 150' % (name, count(plain, f)))
    y1, p1 = m17(40, 0x84, A)
    y2, p2 = m17(40, 0x13, S)
    y3, p3 = m17(40)
    f, s = hear(np.concatenate([D['air']('m17', y, 25, rng) for y in (y1, y2, y3)]), K)
    check(min(count(p, f) for p in (p1, p2, p3)) >= 76, 'three calls, AES-256, the scrambler and clear: %d, %d, %d of 80 each' % tuple(count(p, f) for p in (p1, p2, p3)))
    y, plain = m17(75, 0x84, A)
    f, s = hear(D['air']('m17', y, 25, rng), K, mode=True)
    check(count(plain, f) >= 146, 'as the mode of the main screen, the keys as kept: %d of 150' % count(plain, f))
    keys_test(rng, (0x84, 32), (0x88, 24), 4, (0x12, '1234', '9abc', '9abc'), idmax=0)
if not only or 'dpmre' in only:
    L = build('dpmre', 'VOICE', 8, ('dpmrrx.c', 'amend.c', 'dvrx.c', 'dvfec.c', 'cipher.c'))
    lines(L)
    SIZE, LAST = 7, 0x80

    def dpmr(n, key=0, late=False):
        at, ks = [8 if late else 0], scrambler(key, 784)

        def one(g):
            u = speech(g, 1)[0]
            k = at[0] % 16 * 49
            at[0] += 1
            return PACK(u), D['syms'](ambe([x ^ y for x, y in zip(u, ks[k:])] if key else u))
        D['ambe'] = one
        return D['dpmr'](n, rng, late, 3 if key else 0)
    y, plain = dpmr(20, 12345)
    result('dPMR scrambler', D['air']('dpmr', y, 25, rng), plain, 1, (12345).to_bytes(2, 'big'), (12346).to_bytes(2, 'big'), .95)
    K = [(1, (12345).to_bytes(2, 'big'))]
    for name, key in (('scrambled', 12345), ('clear', 0)):
        y, plain = dpmr(20, key)
        f, s = hear(D['air']('dpmr', y, 13, rng, 120, -1), K)
        check(count(plain, f) >= 144, '13 dB, 120 Hz off, upside down, %s: %d of 160' % (name, count(plain, f)))
        y, plain = dpmr(20, key, late=True)
        f, s = hear(D['air']('dpmr', y, 25, rng), K)
        check(count(plain, f) >= 136 and len(f) - count(plain, f) <= 2, 'come in late, %s: %d of 152' % (name, count(plain, f)))
    (y1, p1), (y2, p2) = dpmr(12, 12345), dpmr(12)
    f, s = hear(np.concatenate([D['air']('dpmr', y, 25, rng) for y in (y1, y2)]), K)
    check(min(count(p1, f), count(p2, f)) >= 88, 'two calls, scrambled and clear: %d and %d of 96' % (count(p1, f), count(p2, f)))
    f, s = hear(D['air']('dpmr', y1, 25, rng), K, mode=True)
    check(count(p1, f) >= 88, 'as the mode of the main screen, the key as kept: %d of 96' % count(p1, f))
print('dve_app_host: ' + ('all passed' if not bad else '%d FAILED' % bad))
sys.exit(bad != 0)
