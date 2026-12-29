#!/usr/bin/env python3
"""The P25-P2-E app (UV-5R-Mini-Apps/p25p2e, or UV5R_APPS) in voice_app_host.py's made-up radio: a site's control channel and Phase 2 calls whose
voice is encrypted here by OpenSSL (p25e_host.py). With the key every voice frame must come out as it was before; without it the call is left alone.
The calls are made from published descriptions: no real site's encrypted call was at hand.     python tests/p25p2e_app_host.py"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
os.environ.setdefault('UV5R_APPS', os.path.join(os.path.dirname(os.path.dirname(HERE)), 'UV-5R-Mini-Apps'))
if not os.path.isdir(os.path.join(os.environ['UV5R_APPS'], 'p25p2e')):
    print('p25p2e_app_host: skipped, no p25p2e in ' + os.environ['UV5R_APPS'])
    sys.exit(0)
import p25e_host as C
import p25p2_host as P2
src = open(os.path.join(HERE, 'voice_app_host.py'), encoding='utf8').read()
exec(src[:src.index("\nL = build('p25'")])
exec(open(os.path.join(HERE, 'e_common.py'), encoding='utf8').read())
STUB = STUB.replace('int %(v)s_Frame', 'void %(v)s_Frame').replace('pass(voice_ms); return 0; }', 'pass(voice_ms); }') + '''
EXPORT void sim_way(uint32_t w) { s_way = (uint8_t)w; }
EXPORT uint32_t sim_nenc(void) { return s_nenc; }
'''
T = open(os.path.join(HERE, 'p25e_app_host.py'), encoding='utf8').read()
part = T[T.index('EXP = [1]'):]
exec(part[:part.index('def imbe(')])                         # rs(): six-bit words and their check
tsbk, b, IDEN, NET, TDMA, OTHER = (G[n] for n in ('tsbk', 'b', 'IDEN', 'NET', 'TDMA', 'OTHER'))
L = build('p25p2e', 'VOICE', 7, ('p2rx.c', 'dvrx.c', 'dvfec.c', 'amend.c', 'c4fm.c', 'tsbk.c', 'cipher.c'))
lines(L)
CC, V1 = 85101250, 85103125
BB = P2.bits_of


def call(tg, supers, rng, alg=0x80, kid=0, key=b'', own=False, start=True, spoil=()):
    """start: with the message that begins it; own: a superframe carries its own indicator; spoil: superframes whose pieces come broken"""
    mi = rng.bytes(8) + b'\0'
    out, plain = [], []

    def ptt(op, m):                                          # P25_host's message, with the indicator and the key ID said
        body = [op << 5] + list(m) + [alg] + b(kid, 2) + b(1234567, 3) + b(tg, 2)
        bits = [v for x in body for v in BB(x, 8)]
        r = bits + [0] * 12
        for i in range(len(bits)):
            if r[i]:
                for k, c in enumerate((1, 1, 0, 0, 0, 1, 0, 0, 1, 0, 1, 1, 1)):
                    r[i + k] ^= c
        bits += [v ^ 1 for v in r[-12:]]
        whole = [int(v) for v in rng.integers(0, 2, 320)]
        for i, v in zip([i for i in range(2, 318) if i not in (74, 75, 244, 245) and not 138 <= i < 180], bits):
            whole[i] = v
        return P2.burst('FACCH-S', msg=whole)
    if start:
        out += [ptt(1, mi)] * 2
    for k in range(supers):
        ks = C.stream(alg, key, mi, 126) if key else None
        after = C.lfsr(mi)
        said = bytes([alg]) + bytes(b(kid, 2)) + (mi if own else after)
        w = rs([int(''.join(map(str, BITS(said)[i:i + 6])), 2) for i in range(0, 96, 6)], 28)
        ess = [v for x in w for v in BB(x, 6)]
        if k in spoil:
            ess[:] = [int(v) for v in rng.integers(0, 2, 264)]
        n = 0
        for i in range(5):
            fr = []
            for u in speech(rng, 4 if i < 4 else 2):
                plain.append(PACK(u))
                fr.append(ambe([x ^ y for x, y in zip(u, BITS(ks[7 * n:7 * n + 7]))] if key else u))
                n += 1
            out.append(P2.burst('4V', fr, ess[24 * i:24 * i + 24]) if i < 4 else P2.burst('2V', fr, ess[96:]))
        out.append(P2.burst('SACCH-S', msg=P2.message(4, rng, fast=False)))
        mi = after
    return out + [ptt(2, bytes(9))] * 2, plain


def grant(ch, tg, opts=4):
    return [opts] + b(ch, 2) + b(tg, 2) + b(55, 3)


def control(secs, words):
    out = []
    while len(out) < 4800 * secs:
        t = len(out) / 4800
        now = [tsbk(0, m, 1) for a, z, m in words if a <= t < z]
        out += frame(0x2A5, 7, [d for m in [IDEN if len(out) // 720 % 2 else TDMA, NET, now[len(out) // 720 % len(now)] if now else OTHER] for d in coded(m)])
    return wire(out, 25, rng)


def at(secs, parts, snr=25):
    x = (rng.standard_normal(int(secs * 24000)) * 700).astype(np.int16)
    for t, one, two in parts:
        calm = [P2.burst('FACCH-U', msg=P2.message(3, rng)) for _ in range(3)]   # the channel is on before the call begins
        w = P2.air(P2.site(calm + list(one), calm + list(two), rng), snr, rng, lead=0)
        x[int(t * 24000):int(t * 24000) + len(w)] = w[:len(x) - int(t * 24000)]
    return x


def hear(secs, words, parts, keys, turn=10, snr=25):
    fresh()
    L.sim_new(turn, 9, 0)
    k = (secs, repr(words))
    if k not in CONTROL:
        CONTROL[k] = control(secs, words)
    signal(L, CC, CONTROL[k])
    signal(L, V1, at(secs, parts, snr))
    L.sim_open(CC, -1)
    L.sim_way(1)
    for alg, kid, key in keys:
        assert cmd('k+ %X %X %s' % (alg, kid, key.hex())) == ['@kept'], (alg, kid)
    L.sim_press(L.sim_menu())
    seal = there = 0
    for t in range(200, int(secs * 1000) - 100, 100):
        L.sim_run(t)
        seal = max(seal, L.sim_seal())
        there += state(L)['tuned'] == V1
    H, n = (ctypes.c_uint8 * 18 * 8192).in_dll(L, 'heard'), state(L)['frames']
    f = [bytes(H[i][:6]) + bytes([H[i][6] & 0x80]) for i in range(min(n, 8192))]
    s = dict(state(L), seal=seal, there=there / 10, enc=L.sim_nenc())
    L.sim_end()
    return f, s


CONTROL = {}
if __name__ == '__main__':
    rng = np.random.default_rng(51)
    G1 = ((2.0, 2.8, grant(0x3004, 1001, 0x44)),)
    other = P2.call(9009, 999, 12, rng)[0]
    for alg, n in C.KEYS.items():
        key, wrong = rng.bytes(n - 1) + b'\1', rng.bytes(n - 1) + b'\2'
        c, plain = call(1001, 10, rng, alg, 0x1234, key)
        parts = ((2.3, c, list(other)),)
        f, s = hear(10, G1, parts, [(alg, 0x1234, key), (alg, 0x1235, wrong)])
        f1, s1 = hear(10, G1, parts, [])
        f2, s2 = hear(10, G1, parts, [(alg, 0x1234, wrong)])
        f3, s3 = hear(10, G1, parts, [(alg, 0x1235, key)])
        a = count(plain, f)
        check(a >= 166 and len(f) - a <= 2 and s['tuned'] == CC and not f1 and not s1['there'] and s1['enc'] and count(plain, f2) <= 1 and not f3 and s3['there'] < 2.6,
              '%s: %d of 180 voice frames as before the encryption, %d wrong; without a key %d played, %.1f s there; with a wrong one %d right; with its ID wrong %d played, %.1f s there; back %s, passed over %d' % (
                  C.L.CIPH_Name(alg).decode(), a, len(f) - a, len(f1), s1['there'], count(plain, f2), len(f3), s3['there'], s['tuned'] == CC, s1['enc']))
    A, R = rng.bytes(32), rng.bytes(5)
    K = [(0x84, 7, A), (0xAA, 9, R)]
    for name, alg, kid, key in (('AES-256', 0x84, 7, A), ('ADP', 0xAA, 9, R), ('clear', 0x80, 0, b'')):
        G2 = ((2.0, 2.8, grant(0x3004, 1001)),)
        c, plain = call(1001, 10, rng, alg, kid, key)
        f, s = hear(8, G2, ((2.3, c[5:], list(other)),), K)
        check(count(plain, f) >= (140 if key else 158) and len(f) - count(plain, f) <= 2, 'come in late, nothing said its beginning, %s: %d of 180, %d wrong' % (name, count(plain, f), len(f) - count(plain, f)))
        if key:
            c, plain = call(1001, 10, rng, alg, kid, key, own=True)
            f, s = hear(8, G2, ((2.3, c, list(other)),), K)
            check(count(plain, f) >= 170, 'a site that sends each superframe\'s own indicator, %s: %d of 180, %d wrong' % (name, count(plain, f), len(f) - count(plain, f)))
            c, plain = call(1001, 10, rng, alg, kid, key, spoil=(2, 3, 6))
            f, s = hear(8, G2, ((2.3, c, list(other)),), K)
            check(count(plain, f) >= 170, 'the pieces of three superframes broken, %s: %d of 180, %d wrong' % (name, count(plain, f), len(f) - count(plain, f)))
    for snr in (18, 16):
        r = []
        for alg, kid, key in ((0x80, 0, b''), (0x84, 7, A)):
            c, plain = call(1001, 10, rng, alg, kid, key)
            f, s = hear(8, G2, ((2.3, c, list(other)),), K, snr=snr)
            first = {p[:3] for p in f}
            r.append(sum(p[:3] in first for p in plain))
        check(r[0] > 90 and r[1] >= .8 * r[0] - 18, '%d dB in 12.5 kHz: the protected bits right in %d of 180 frames clear, %d encrypted' % (snr, *r))
    c1, p1 = call(1001, 5, rng, 0x84, 7, A)
    c2, p2 = call(2002, 5, rng, 0xAA, 9, R)
    c3, p3 = call(3003, 5, rng)
    W = ((2, 2.8, grant(0x3004, 1001, 0x44)), (7, 7.8, grant(0x3005, 2002, 0x44)), (12, 12.8, grant(0x3004, 3003)))
    f, s = hear(17, W, ((2.3, c1, []), (7.3, [], c2), (12.3, c3, [])), K, turn=25)
    check(min(count(p, f) for p in (p1, p2, p3)) >= 84 and not s['lost'] and s['tuned'] == CC, 'three calls followed, AES-256, ADP and clear: %d, %d, %d of 90 each' % tuple(count(p, f) for p in (p1, p2, p3)))
    keys_test(rng, (0x84, 32), (0x81, 8), 1, (0xAA, '0102030405', '0f1e2d3c4b', '0f1e2d3c4b'), F=CC)
    print('p25p2e_app_host: ' + ('all passed' if not bad else '%d FAILED' % bad))
    sys.exit(bad != 0)
