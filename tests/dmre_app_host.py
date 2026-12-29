#!/usr/bin/env python3
"""The DMR-E app (UV-5R-Mini-Apps/dmre, or UV5R_APPS) in voice_app_host.py's made-up radio: calls whose voice is encrypted here (AES and DES by
OpenSSL, RC4 by a plain one checked against it), as the published descriptions and DSD-FME's reading of them have it. With the key every voice
frame must come out as it was; without it, or with another, nothing of the call. No radio's own signal was at hand: what the makers do
differently from the descriptions this cannot show.
    python tests/dmre_app_host.py"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
os.environ.setdefault('UV5R_APPS', os.path.join(os.path.dirname(os.path.dirname(HERE)), 'UV-5R-Mini-Apps'))
if not os.path.isdir(os.path.join(os.environ['UV5R_APPS'], 'dmre')):
    print('dmre_app_host: skipped, no dmre in ' + os.environ['UV5R_APPS'])
    sys.exit(0)
from p25e_host import rc4
from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
try:
    from cryptography.hazmat.decrepit.ciphers.algorithms import TripleDES
except ImportError:
    TripleDES = algorithms.TripleDES
src = open(os.path.join(HERE, 'voice_app_host.py'), encoding='utf8').read()
exec(src[:src.index("\nL = build('p25'")])
exec(open(os.path.join(HERE, 'e_common.py'), encoding='utf8').read())
src = open(os.path.join(HERE, 'dmr_host.py'), encoding='utf8').read()
D = {}
exec('import numpy as np\n' + src[src.index('def bits_of'):src.index('room = (ctypes.c_uint64')], D)
L = build('dmre', 'AVOICE', 8, ('dmrrx.c', 'amend.c', 'cipher.c'))
lines(L)
F0 = 45000000
BASIC, H40, H128, H256, DES, A256, A128, RC4 = 2, 3, 4, 5, 0x81, 0x84, 0x89, 0xAA
STD = {RC4: 1, DES: 2, A128: 4, A256: 5}


def step(v, alg, n=32):
    for _ in range(n):
        v = (v << 1 | (v >> 31 ^ v >> 3 ^ v >> 1 if alg == RC4 else v >> 31 ^ v >> 21 ^ v >> 1 ^ v) & 1) & 0xFFFFFFFF
    return v


# Motorola's 255 patterns: some of the published list, the rest from the rule they follow
LIST = {1: 0x1F00, 2: 0xE300, 3: 0xFC00, 7: 0xD903, 12: 0x6F06, 31: 0xB51E, 0x55: 0x3752, 0x9C: 0x0497, 0xAA: 0xAFA4, 0xC3: 0x9AC0, 0xD0: 0x84D0, 0xD7: 0xB9D9, 0xDF: 0xEDD3, 0xF8: 0x41F5, 0xFF: 0x98F6}


def stream(alg, key, mi):
    """a superframe's: 18 frames of 49 bits"""
    if alg == BASIC:
        v = LIST[key[0]]
        return [BITS(((v & 0xFF0F) << 32 | v << 16 | v).to_bytes(6, 'big')) + [0]] * 18
    if alg in (H40, H128, H256):
        b = BITS(key)
        return [[b[(49 * n + i) % len(b)] for i in range(49)] for n in range(18)]
    m = mi.to_bytes(4, 'big')
    if alg == RC4:
        s = rc4(key + m, 256 + 126)[256:]
    else:
        iv, v = b'', mi
        for _ in range(4):
            iv += v.to_bytes(4, 'big')
            v = step(v, alg)
        e = Cipher(TripleDES(key * 3), modes.OFB(iv[:8])) if alg == DES else Cipher(algorithms.AES(key), modes.OFB(iv))
        n = 8 if alg == DES else 16
        s = e.encryptor().update(bytes(n + 126))[n:]
    return [BITS(s[7 * n:7 * n + 7])[:49] for n in range(18)]


def golay24(d):
    w = golay23w(d)
    return D['bits_of'](w << 1 | bin(w).count('1') & 1, 24)


def pieces(mi):                                              # the indicator as the lowest bits of six bursts' three frames carry it
    c = 0
    for x in D['bits_of'](mi, 32) + [0] * 4:
        c = c << 1 | x
        c ^= 0x13 if c & 16 else 0
    b = D['bits_of'](mi << 4 | c ^ 15, 36)
    w = [golay24(int(''.join(map(str, b[12 * j:12 * j + 12])), 2)) for j in range(3)]
    return [[w[f][12 * (k // 3) + 4 * (k % 3):][:4] for f in range(3)] for k in range(6)]


def single(kid, n):                                          # burst F's middle: key ID and cipher, two rows
    d = D['bits_of'](kid << 3 | n, 11)
    d += D['par'](d, D['H16'])
    out = [0] * 32
    for i in range(32):
        out[i] = d[i // 2 + (8 if i > 16 else 0)] if i % 2 == 0 and i < 0 else 0
    for i in range(16):
        out[i] = d[i // 2] if i % 2 == 0 else d[8 + (i - 1) // 2]
        out[16 + i] = d[8 + i // 2] if i % 2 == 0 else d[(i - 1) // 2]
    return out


SIL = BITS(bytes.fromhex('F801A99F8CE080'))[:49]


def call(nsf, rng, alg=0, key=b'', kid=0, header=True, pi=True, fid=None, kind='bs', own=False, silence=(), cc=1, dst=91):
    """own: a superframe carries its own indicator, not the next one's"""
    lc = D['lc_bytes'](1234567, dst, True, 0x40 if alg else 0)
    fid = (0x68 if alg in (H40, H128, H256) else 0x10 if alg else 0) if fid is None else fid
    lc = [lc[0], fid] + list(lc[2:])
    out, plain, mi, n = [], [], int(rng.integers(1, 1 << 32)), STD.get(alg)
    if header:
        out += [D['data_burst'](kind + '_d', cc, 1, D['full_lc'](lc, 0x96))] * 2
        if n and pi:
            out.append(D['data_burst'](kind + '_d', cc, 0, D['crc_block']([n | 0x20, 0x10, kid] + list(mi.to_bytes(4, 'big')) + [0, 0, 91], 0x6969)))
    emb = D['emb_pieces'](lc)
    for sf in range(nsf):
        ks = stream(alg, key, mi) if alg else None
        le = pieces(mi if own else step(mi, alg)) if n else None
        for k in range(6):
            fr = []
            for f, u in enumerate(speech(rng, 3)):
                quiet = (sf, k) in silence
                u = list(SIL) if quiet else u
                plain.append(u)
                e = u if not alg or quiet and alg != BASIC else [x ^ y for x, y in zip(u, ks[3 * k + f])]
                if n:
                    e = e[:45] + le[k][f][::-1]
                fr.append(ambe(e))
            if k == 0:
                mid = D['SYNC'][kind + '_v']
            else:
                e = D['emb_word'](cc, [1, 3, 3, 2, 0][k - 1])
                mid = e[:8] + (emb[k - 1] if k <= 4 else single(kid, n) if n else [0] * 32) + e[8:]
            out.append(D['voice_burst'](fr, mid))
        mi = step(mi, alg)
    return out + [D['data_burst'](kind + '_d', cc, 2, D['full_lc'](lc, 0x99))], [cut(PACK(u)) for u in plain]


cut = lambda b: bytes(b[:5]) + bytes([b[5] & 0xF8])


def on_air(rng, *calls, two=None, snr=25, inv=False):
    noise = lambda s: [int(v) for v in rng.choice([-3, -1, 1, 3], int(4800 * s))]
    one = []
    for c in calls:
        one += c + [None] * 14
    x = D['air'](noise(.2) + D['base_station'](one, two or [None], rng, 1) + noise(.3), snr, rng, inv=inv)
    return np.concatenate([x, (rng.standard_normal(7200) * 700).astype(np.int16)])


def got():
    H, n = (ctypes.c_uint8 * 18 * 8192).in_dll(L, 'heard'), state(L)['frames']
    return [cut(bytes(H[i])) for i in range(min(n, 8192))]


def hear(x, keys, turn=10):
    fresh()
    L.sim_new(turn, 9, 0)
    signal(L, F0, x)
    L.sim_open(F0, -1)
    for alg, kid, key in keys:
        assert cmd('k+ %X %X %s' % (alg, kid, key.hex())) == ['@kept'], (alg, kid)
    L.sim_press(L.sim_menu())
    seal = 0
    for t in range(200, len(x) // 24 - 10, 100):
        L.sim_run(t)
        seal = max(seal, L.sim_seal())
    f, s = got(), state(L)
    s['seal'] = seal
    L.sim_end()
    return f, s


if __name__ == '__main__':
    rng = np.random.default_rng(41)
    NAMES = {BASIC: 'basic (Motorola)', H40: 'basic 40 (Hytera)', H128: 'basic 128', H256: 'basic 256', RC4: 'RC4', DES: 'DES', A128: 'AES-128', A256: 'AES-256'}
    for alg, n in ((BASIC, 1), (H40, 5), (H128, 16), (H256, 32), (RC4, 5), (DES, 8), (A128, 16), (A256, 32)):
        key, wrong = rng.bytes(n - 1) + b'\x1F', rng.bytes(n - 1) + b'\x0C'
        kid = 0x1A if alg in STD else 0
        c, plain = call(9, rng, alg, key, kid)               # 3.2 s
        x = on_air(rng, c)
        f, s = hear(x, [(alg, kid, key)])
        f1, s1 = hear(x, [])
        f2, s2 = hear(x, [(alg, kid, wrong)])
        a = count(plain, f)
        check(a >= 156 and len(f) - a <= 3 and not f1 and s1['seal'] == 3 and count(plain, f2) <= 1,
              '%s: %d of 162 voice frames as before the encryption, %d wrong; without the key %d played, with a wrong one %d right' % (NAMES[alg], a, len(f) - a, len(f1), count(plain, f2)))
    for v in sorted(LIST):
        c, plain = call(2, rng, BASIC, bytes([v]))
        f, s = hear(on_air(rng, c), [(BASIC, 0, bytes([v]))])
        if count(plain, f) < 34:
            check(False, 'basic key %d: %d of 36' % (v, count(plain, f)))
    check(True, 'basic keys %s' % ' '.join(map(str, sorted(LIST))))
    A, R, B = rng.bytes(32), rng.bytes(5), b'\x55'
    K = [(A256, 7, A), (RC4, 9, R), (BASIC, 0, B)]
    for name, alg, key, kid in (('AES-256', A256, A, 7), ('RC4', RC4, R, 9), ('basic', BASIC, B, 0), ('clear', 0, b'', 0)):
        c, plain = call(9, rng, alg, key, kid)
        f, s = hear(on_air(rng, c[3 + (2 if alg in STD else 0):]), K)
        lost = 162 - count(plain, f)
        check(lost <= 40 and len(f) - count(plain, f) <= 4, 'come in late, no header, %s: %d of 162, %d wrong' % (name, count(plain, f), len(f) - count(plain, f)))
        if alg in STD:
            c, plain = call(9, rng, alg, key, kid, own=True)
            f, s = hear(on_air(rng, c), K)
            check(count(plain, f) >= 156, 'a radio that sends each superframe\'s own indicator, %s: %d of 162, %d wrong' % (name, count(plain, f), len(f) - count(plain, f)))
            c, plain = call(9, rng, alg, key, kid, pi=False)
            f, s = hear(on_air(rng, c), K)
            check(count(plain, f) >= 126 and len(f) - count(plain, f) <= 20, 'the privacy header not there, %s: %d of 162, %d wrong' % (name, count(plain, f), len(f) - count(plain, f)))
        c, plain = call(9, rng, alg, key, kid, silence=((2, 1), (4, 3), (4, 4)))
        f, s = hear(on_air(rng, c), K)
        check(count(plain, f) >= 156 and len(f) - count(plain, f) <= 3, 'frames of silence in between, %s: %d of 162' % (name, count(plain, f)))
    for snr in (18, 15, 13):
        r = []
        for alg, key, kid in ((0, b'', 0), (A256, A, 7), (RC4, R, 9)):
            g = np.random.default_rng(6)
            c, plain = call(20, g, alg, key, kid)
            f, s = hear(on_air(g, c, snr=snr, inv=True), K)
            first = {p[:3] for p in f}
            r.append(sum(p[:3] in first for p in plain))
        check(min(r[1:]) >= .85 * r[0] - 18 and r[0] > 200, 'SNR %d dB, upside down: the protected bits right in %d of 360 frames clear, %d AES-256, %d RC4' % (snr, *r))
    c1, p1 = call(6, rng, A256, A, 7)
    c2, p2 = call(6, rng, BASIC, B)
    c3, p3 = call(6, rng)
    f, s = hear(on_air(rng, c1, c2, c3), K)
    check(min(count(p, f) for p in (p1, p2, p3)) >= 100, 'three calls, AES-256, basic and clear: %d, %d, %d of 108 each' % tuple(count(p, f) for p in (p1, p2, p3)))
    c1, p1 = call(9, rng, A256, rng.bytes(32), 8)
    c2, p2 = call(9, rng, RC4, R, 9, dst=92)
    f, s = hear(on_air(rng, c1, two=c2), K)
    check(count(p2, f) >= 150 and not count(p1, f), 'slot 1 without its key, slot 2 with it: %d and %d of 162' % (count(p1, f), count(p2, f)))
    keys_test(rng, (A256, 32), (DES, 8), 0, (BASIC, 'FE', '254', 'fe'), idmax=255, own_id=0, noid=True)
    print('dmre_app_host: ' + ('all passed' if not bad else '%d FAILED' % bad))
    sys.exit(bad != 0)
