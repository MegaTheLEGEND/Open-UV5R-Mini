#!/usr/bin/env python3
"""The NXDN-E app (UV-5R-Mini-Apps/nxdne, or UV5R_APPS) in voice_app_host.py's made-up radio: calls whose voice is encrypted (DES and AES-256 by
OpenSSL, the scrambler by a register written here from its description), with noise. With the key every voice frame must come out as it was before;
without it, with another key or ID nothing of the call. The calls are made from our reading of the published layouts: no radio's own was at hand.
    python tests/nxdne_app_host.py"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
os.environ.setdefault('UV5R_APPS', os.path.join(os.path.dirname(os.path.dirname(HERE)), 'UV-5R-Mini-Apps'))
if not os.path.isdir(os.path.join(os.environ['UV5R_APPS'], 'nxdne')):
    print('nxdne_app_host: skipped, no nxdne in ' + os.environ['UV5R_APPS'])
    sys.exit(0)
import p25e_host as C                                        # OpenSSL's key streams
src = open(os.path.join(HERE, 'voice_app_host.py'), encoding='utf8').read()
exec(src[:src.index("\nL = build('p25'")])
exec(open(os.path.join(HERE, 'e_common.py'), encoding='utf8').read())
src = open(os.path.join(HERE, 'nxdn_host.py'), encoding='utf8').read()
N = {}
exec('import numpy as np, os\nfrom scipy import signal\n__file__ = %r\n' % os.path.join(HERE, 'nxdn_host.py') + src[src.index('SCR = '):src.index('bad = 0')] + src[src.index('def crc16cac'):src.index('for sps, snr, need')], N)
bits_of, conv, sacch_bits, lich_bits, FSW, SCR, LEVEL4 = (N[n] for n in ('bits_of', 'conv', 'sacch_bits', 'lich_bits', 'FSW', 'SCR', 'LEVEL'))
STUB += 'EXPORT void sim_96(int on) { gNxdn96 = on; }\n'
L = build('nxdne', 'AVOICE', 8, ('nxdnrx.c', 'amend.c', 'cipher.c'))
lines(L)
F0 = 45000000


def scrambler(key, n):                                       # 15 bits, the lowest out, it and the next one in at the top
    r, out = [key >> i & 1 for i in range(15)], []
    for _ in range(n):
        out.append(r[0])
        r = r[1:] + [r[0] ^ r[1]]
    return out


def facch_bits(msg):                                         # 80 bits
    c = 0xFFF
    for x in msg:
        top = c >> 11
        c = (c << 1 & 0xFFF) ^ (0x80F if x ^ top else 0)
    coded = conv(msg + bits_of(c, 12) + [0] * 4)
    kept = [v for i, v in enumerate(coded) if i % 4 != 1]
    out = [0] * 144
    for i in range(144):
        out[(i % 16) * 9 + i // 16] = kept[i]
    return out


def frame(fct, opt, sacch, rest):
    bits = FSW + lich_bits(1, fct, opt, 1) + sacch + rest
    by = bytes(int(''.join(map(str, bits[i * 8:i * 8 + 8])), 2) ^ SCR[i] for i in range(48))
    bb = BITS(by)
    return [LEVEL4[(bb[2 * i], bb[2 * i + 1])] for i in range(192)]


def call(supers, rng, kind=0, kid=0, key=b'', head=True, steal=(), dst=200, half96=False):
    """kind: 0 clear, 1 the scrambler, 2 DES, 3 AES. Superframes with VCALL and VCALL_IV in turns, the indicator for the two after the next; before
    them a frame with both as FACCH1. steal: (superframe, part) whose first half is a FACCH1.
    half96: as NXDN96 sends voice, in every other frame, a FACCH1 twice in the others. -> levels, the frames as they were (7 bytes)"""
    b8 = lambda v: BITS(bytes(v))
    vcall = b8([1, 0, 0, 1000 >> 8, 1000 & 255, dst >> 8, dst & 255, kind << 6 | kid, 0])
    ivs = [rng.bytes(8) for _ in range(supers // 2 + 2)]
    iv = lambda n: b8(b'\x03' + ivs[n])
    out, plain = [], []
    if head:
        out += frame(0, 0, sacch_bits(0, 5, [0] * 18), facch_bits(vcall + b8([0])) + facch_bits((iv(0) if kind > 1 else vcall) + b8([0])))
    for sf in range(supers):
        if kind == 1:
            ks = scrambler(key, 784)
        elif kind:
            ks = BITS(C.stream(0x81 if kind == 2 else 0x84, key, ivs[sf // 2] + b'\0', 196))[784 * (sf % 2):]
        msg = iv(sf // 2 + 1) if kind > 1 and sf % 2 else vcall
        for part in range(4):
            v = speech(rng, 4)
            e = [[x ^ y for x, y in zip(u, ks[49 * (4 * part + i):])] if kind else u for i, u in enumerate(v)]
            half = (sf, part) in steal
            if half96 and part % 2:
                out += frame(2, 0, sacch_bits(3 - part, 5, msg[18 * part:18 * part + 18]), facch_bits(vcall + b8([0])) * 2)
                continue
            rest = facch_bits(vcall + b8([0])) + sum(map(ambe, e[2:]), []) if half else sum(map(ambe, e), [])
            plain += [PACK(u) for u in (v[2:] if half else v)]
            out += frame(2, 1 if half else 3, sacch_bits(3 - part, 5, msg[18 * part:18 * part + 18]), rest)
    return out, plain


def on_air(secs, parts, rng, snr=25, sps=10):
    x = (rng.standard_normal(int(secs * 24000)) * 700).astype(np.int16)
    for t, sym in parts:
        w = N['air'](sym, snr, rng, sps=sps)[:len(x) - int(t * 24000)]
        x[int(t * 24000):int(t * 24000) + len(w)] = w
    return x


def got():
    H, n = (ctypes.c_uint8 * 18 * 8192).in_dll(L, 'heard'), state(L)['frames']
    return [bytes(H[i][:6]) + bytes([H[i][6] & 0x80]) for i in range(min(n, 8192))]


def hear(x, keys, turn=10):
    fresh()
    L.sim_new(turn, 9, 0)
    signal(L, F0, x)
    L.sim_open(F0, -1)
    for alg, kid, key in keys:
        assert cmd('k+ %X %X %s' % (alg, kid, key.hex())) == ['@kept'], (alg, kid)
    L.sim_press(L.sim_menu())
    L.sim_run(len(x) // 24 - 10)
    f, s = got(), state(L)
    s['seal'] = L.sim_seal()
    L.sim_end()
    return f, s


ALG = {1: 0x01, 2: 0x81, 3: 0x84}
if __name__ == '__main__':
    rng = np.random.default_rng(21)
    for kind, n in ((1, 2), (2, 8), (3, 32)):
        key, wrong = rng.bytes(n), rng.bytes(n)
        if kind == 1:
            key, wrong = (12345).to_bytes(2, 'big'), (12346).to_bytes(2, 'big')
        sym, plain = call(10, rng, kind, 33, 12345 if kind == 1 else key)      # 3.2 s
        x = on_air(5, ((.6, sym),), rng)
        f, s = hear(x, [(ALG[kind], 33, key), (ALG[kind], 34, wrong)])
        f1, s1 = hear(x, [])
        f2, s2 = hear(x, [(ALG[kind], 33, wrong)])
        f3, s3 = hear(x, [(ALG[kind], 34, key)])
        a = count(plain, f)
        check(a >= 156 and len(f) - a <= 3 and not f1 and s1['seal'] == 3 and count(plain, f2) <= 1 and not f3,
              '%s: %d of 160 voice frames as before the encryption, %d wrong; without the key %d played, with a wrong one %d right, with its ID wrong %d played' % (
                  {0x01: 'SCRAMBLER', 0x81: 'DES', 0x84: 'AES-256'}[ALG[kind]], a, len(f) - a, len(f1), count(plain, f2), len(f3)))
    # (a frame or two after a call's end can be noise: the plain NXDN app's decoder does that too)
    A = rng.bytes(32)
    K = [(0x84, 7, A), (0x01, 9, (321).to_bytes(2, 'big'))]
    sym, plain = call(10, rng)
    f, s = hear(on_air(5, ((.6, sym),), rng), K)
    check(count(plain, f) >= 144, 'a clear call beside the keys: %d of 160' % count(plain, f))
    for kind, key, least, what in ((3, A, 96, 'AES-256'), (1, 321, 112, 'the scrambler')):
        sym, plain = call(10, rng, kind, 7 if kind == 3 else 9, key, head=False)
        f, s = hear(on_air(5, ((.6, sym[700:]),), rng), K)
        check(count(plain, f) >= least and len(f) - count(plain, f) <= 3, 'come in late, no header, %s: %d of 160, %d wrong' % (what, count(plain, f), len(f) - count(plain, f)))
        sym, plain = call(10, rng, kind, 7 if kind == 3 else 9, key, steal=((2, 1), (3, 0), (5, 3)))
        f, s = hear(on_air(5, ((.6, sym),), rng), K)
        check(count(plain, f) >= len(plain) - 4 and len(f) - count(plain, f) <= 3, 'voice frames stolen for messages, %s: %d of %d, %d wrong' % (what, count(plain, f), len(plain), len(f) - count(plain, f)))
    # noise: encrypted as well as clear
    for snr in (8, 6, 4):
        r = []
        for kind in (0, 3):
            g = np.random.default_rng(5)
            sym, plain = call(20, g, kind, 7, A)
            f, s = hear(np.concatenate([(g.standard_normal(14400) * 700).astype(np.int16), N['air'](sym, snr, g), (g.standard_normal(12000) * 700).astype(np.int16)]), K)
            first = {p[:3] for p in f}                       # the protected bits
            r.append(sum(p[:3] in first for p in plain))
        check(r[1] >= .85 * r[0] - 8 and r[0] > 200, 'SNR %d dB a sample: the protected bits right in %d of 320 frames clear, %d encrypted' % (snr, r[0], r[1]))
    c1, p1 = call(4, rng, 3, 7, A)
    c2, p2 = call(4, rng, 1, 9, 321)
    c3, p3 = call(4, rng)
    f, s = hear(on_air(10, ((.6, c1), (3.6, c2), (6.6, c3)), rng), K)
    check(min(count(p, f) for p in (p1, p2, p3)) >= 48, 'three calls, AES-256, the scrambler and clear: %d, %d and %d of 64 each' % tuple(count(p, f) for p in (p1, p2, p3)))
    L.sim_96(1)
    sym, plain = call(20, rng, 3, 7, A, half96=True)
    f, s = hear(on_air(5, ((.6, sym),), rng, sps=5), K)
    check(count(plain, f) >= 150, 'NXDN96, AES-256: %d of 160' % count(plain, f))
    L.sim_96(0)
    keys_test(rng, (0x84, 32), (0x81, 8), 0, (0x01, '1234', '12345', '3039'), idmax=63)
    # as a mode, the keys as kept
    sym, plain = call(10, rng, 3, 7, A)
    x = on_air(5, ((.6, sym),), rng)
    fresh()
    L.sim_new(10, 9, 0)
    signal(L, F0, x)
    L.sim_open(F0, -1)
    cmd('k+ 84 7 ' + A.hex())
    L.sim_tick(3000)
    L.sim_end()
    L.sim_new(10, 9, 0)
    signal(L, F0, x)
    L.sim_squelch(500, 4900)
    L.sim_mode(F0)
    L.sim_run(4900)
    f = got()
    L.sim_end()
    check(count(plain, f) >= 144, 'as the mode of the main screen: %d of 160 frames' % count(plain, f))
    print('nxdne_app_host: ' + ('all passed' if not bad else '%d FAILED' % bad))
    sys.exit(bad != 0)
