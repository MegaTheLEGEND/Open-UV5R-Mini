#!/usr/bin/env python3
"""The P25-E app (UV-5R-Mini-Apps/p25e, or UV5R_APPS) in voice_app_host.py's made-up radio: calls whose voice is encrypted by OpenSSL (p25e_host.py),
sent as C4FM with noise. With the key every voice frame must come out as it was before the encryption; without it, with another key or another key
ID, nothing may be played or what is played must not be the call. Keys by the page's lines and by the keypad, kept, and gone when deleted.
    python tests/p25e_app_host.py"""
import os, shutil, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import p25e_host as C                                        # leaves by itself without the app or the package
src = open(os.path.join(HERE, 'voice_app_host.py'), encoding='utf8').read()
exec(src[:src.index("\nL = build('p25'")])
golay23, HAM15, RUNS, dibits, nid = (G[n] for n in ('golay23', 'HAM15', 'RUNS', 'dibits', 'nid'))
tsbk, b, IDEN, NET, OTHER = (G[n] for n in ('tsbk', 'b', 'IDEN', 'NET', 'OTHER'))
exec(open(os.path.join(HERE, 'e_common.py'), encoding='utf8').read())
STUB = STUB.replace('heard[8192][18]', 'heard[8192][30]')
STUB = STUB.replace('%(v)s_Frame(const uint8_t *bits, int16_t *out)', '%(v)s_Frame(const uint8_t *bits, const uint8_t *over, int16_t *out)')
STUB = STUB.replace('if (frames < 8192u) memcpy(heard[frames], bits, %(n)d);', 'if (frames < 8192u) { memcpy(heard[frames], bits, 18); memset(heard[frames] + 18, 0, 12); if (over) { memcpy(heard[frames] + 18, over, 11); heard[frames][29] = 1; } }')
L = build('p25e', 'VOICE', 18, ('c4fm.c', 'tsbk.c', 'cipher.c', 'rs64.c'))
C.L.CIPH_Name.restype = ctypes.c_char_p
EXP = [1]
for _ in range(62):
    EXP.append(EXP[-1] << 1 ^ (0x43 if EXP[-1] & 32 else 0))
LOG = {v: i for i, v in enumerate(EXP)}
mul = lambda x, y: EXP[(LOG[x] + LOG[y]) % 63] if x and y else 0


def rs(data, check):                                         # six-bit words and their check
    g = [1]
    for i in range(1, check + 1):
        g = [(g[j] if j < len(g) else 0) ^ (mul(g[j - 1], EXP[i]) if j else 0) for j in range(len(g) + 1)]
    r = list(data) + [0] * check
    for i in range(len(data)):
        f = r[i]
        for j in range(check + 1):
            r[i + j] ^= mul(f, g[j])
    return list(data) + r[-check:]


def imbe(u):
    """the 144 bits sent of a voice frame of 88 (p25_host.py's voice_frame with the bits given)"""
    v, c, at = u, [], 0
    for n in (12, 12, 12, 12, 11, 11, 11, 7):
        w = int(''.join(map(str, v[at:at + n])), 2)
        at += n
        if n == 12:
            w = golay23(w)
        elif n == 11:
            w, s = w << 4, 0
            for i in range(4, 15):
                s ^= HAM15[i] * (w >> i & 1)
            w |= s
        c.append(w)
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


six = lambda y: [int(''.join(map(str, BITS(y)[i:i + 6])), 2) for i in range(0, 8 * len(y), 6)]


def header(alg, kid, mi, tg):
    out = []
    for h in rs(six(mi + bytes([0, alg]) + kid.to_bytes(2, 'big') + tg.to_bytes(2, 'big')), 16):
        w = golay23(h)
        w = w << 1 | bin(w).count('1') & 1
        out += [w >> (17 - i) & 1 for i in range(18)]
    out += [0] * 10
    return frame(0x2A5, 0, [out[i] << 1 | out[i + 1] for i in range(0, 658, 2)])


def unit(second, voice, words):
    bits = [0] * 1680
    for at, v in zip(VOICE, voice):
        bits[at:at + 144] = imbe(v)
    for i, h in enumerate(words):
        d, s = [h >> (5 - j) & 1 for j in range(6)], 0
        for j in range(6):
            s ^= HAM[j] * d[j]
        at = WORDS[i // 4] + i % 4 * 10
        bits[at:at + 10] = d + [s >> 3 & 1, s >> 2 & 1, s >> 1 & 1, s & 1]
    return frame(0x2A5, 10 if second else 5, [bits[i] << 1 | bits[i + 1] for i in range(112, 1680, 2)])


def call(pairs, rng, alg=0x80, kid=0, key=b'', tg=1001, src_id=1234567, head=True, drop=()):
    """symbols, and the 11 bytes of each voice frame before the encryption; drop: units sent as noise"""
    mi = bytes(9) if alg == 0x80 else rng.bytes(8) + b'\0'
    sym, plain = header(alg, kid, mi, tg) if head else [], []
    for p in range(pairs):
        ks = C.stream(alg, key, mi) if alg != 0x80 else bytes(213)
        mi = C.lfsr(mi) if alg != 0x80 else mi
        for second in (0, 1):
            v = [rng.bytes(11) for _ in range(9)]
            plain += v
            at = [101 * second + 11 + 11 * k + (2 if k == 8 else 0) for k in range(9)]
            e = [BITS(bytes(x ^ y for x, y in zip(f, ks[a:a + 11]))) for f, a in zip(v, at)]
            words = rs(six(mi + bytes([alg]) + kid.to_bytes(2, 'big')), 8) if second else six(bytes([0, 0, 4, 0]) + tg.to_bytes(2, 'big') + src_id.to_bytes(3, 'big') + bytes(9))
            u = unit(second, e, words)
            sym += [int(x) for x in rng.integers(0, 4, len(u))] if 2 * p + second in drop else u
    return sym + frame(0x2A5, 3, []), plain


def got():
    """the 11 bytes of each frame that was played, the key stream taken off (as voice.c does), and how many had one"""
    H, n, out, sealed = (ctypes.c_uint8 * 30 * 8192).in_dll(L, 'heard'), state(L)['frames'], [], 0
    for i in range(min(n, 8192)):
        h = bytes(H[i])
        c, bits = [], BITS(h[:18])
        for w, m in enumerate((23, 23, 23, 23, 15, 15, 15, 7)):
            v = 0
            for a, k, hi in RUNS[w]:
                for _ in range(k):
                    v = v << 1 | bits[2 * a + (not hi)]
                    a, hi = a + 3, not hi
            c.append(v)
        p = 16 * (c[0] >> 11)
        for w in range(1, 7):
            for j in range((23, 23, 23, 23, 15, 15, 15)[w] - 1, -1, -1):
                p = (173 * p + 13849) & 0xFFFF
                c[w] ^= (p >> 15) << j
        u = ''.join(format(v >> s, '0%db' % k) for v, s, k in zip(c, (11, 11, 11, 11, 4, 4, 4, 0), (12, 12, 12, 12, 11, 11, 11, 7)))
        u = bytes(int(u[j:j + 8], 2) for j in range(0, 88, 8))
        out.append(bytes(x ^ y for x, y in zip(u, h[18:29])) if h[29] else u)
        sealed += h[29]
    return out, sealed


lines(L)
F0 = 45000000


def hear(x, keys, turn=10, during=()):
    """opens the app with these keys, listens; -> frames played, state"""
    fresh()
    L.sim_new(turn, 9, 0)
    signal(L, F0, x)
    L.sim_open(F0, -1)
    for alg, kid, key in keys:
        assert cmd('k+ %X %X %s' % (alg, kid, key.hex())) == ['@kept'], (alg, kid)
    L.sim_press(L.sim_menu())
    L.sim_run(len(x) // 24 - 10)
    f, sealed = got()
    s = state(L)
    s['seal'], s['sealed'] = L.sim_seal(), sealed
    L.sim_end()
    return f, s


if __name__ == '__main__':
    rng = np.random.default_rng(11)
    for alg, n in C.KEYS.items():
        key, wrong = rng.bytes(n), rng.bytes(n)
        sym, plain = call(10, rng, alg, 0x1A2B, key)         # 3.6 s
        x = at_times(5, ((.6, sym),), rng)
        f, s = hear(x, [(alg, 0x1A2B, key), (alg, 0x1A2C, wrong)])
        a = count(plain, f)
        f1, s1 = hear(x, [])
        f2, s2 = hear(x, [(alg, 0x1A2B, wrong)])
        f3, s3 = hear(x, [(alg, 0x1A2C, key)])
        name = C.L.CIPH_Name(alg).decode()
        check(a >= 178 and s['frames'] == s['sealed'] and not f1 and s1['seal'] == 3 and not count(plain, f2) and not f3,
              'cipher %s: %d of 180 voice frames bit for bit as before the encryption; without the key %d played, with a wrong one %d right, with its ID wrong %d played' % (
                  name, a, len(f1), count(plain, f2), len(f3)))
    A = rng.bytes(32)
    K = [(0x84, 7, A)]
    sym, plain = call(10, rng)
    f, s = hear(at_times(5, ((.6, sym),), rng), K)
    # noise that looks like a sync just before a call can hide its first units (the P25 app's decoder does the same): 27 frames, one call in 16
    check(count(plain, f) >= 151 and not s['sealed'], 'a clear call beside the keys: %d of 180' % count(plain, f))
    f, s = hear(at_times(5, ((.6, sym),), rng), [])
    check(count(plain, f) >= 151, 'a clear call, no key in the app: %d of 180' % count(plain, f))
    sym, plain = call(10, rng, 0x84, 7, A, head=False)
    f, s = hear(at_times(5, ((.6, sym),), rng), K)
    check(count(plain[9:], f) >= 169 and len(f) <= 172, 'come in late, no header: %d of the 171 frames after the first unit, %d played' % (count(plain[9:], f), len(f)))
    x = at_times(5, ((.6, sym),), rng)
    x[:int(24000 * 1.05)] = (rng.standard_normal(int(24000 * 1.05)) * 700).astype(np.int16)
    f, s = hear(x, K)
    check(count(plain[27:], f) >= 150 and len(f) - count(plain, f) <= 3, 'come in in the middle of a second unit: %d of 153, %d played wrong' % (count(plain[27:], f), len(f) - count(plain, f)))
    for lost in ((6,), (7,), (6, 7), (5, 6, 7, 8, 9)):
        sym, plain = call(10, rng, 0x84, 7, A, drop=lost)
        f, s = hear(at_times(5, ((.6, sym),), rng), K)
        rest = [p for i, p in enumerate(plain) if i // 9 not in lost]
        junk = len(f) - count(plain, f)
        check(count(rest, f) >= len(rest) - 28 and junk <= 28, 'units %s lost: %d of the other %d frames, %d played wrong' % (lost, count(rest, f), len(rest), junk))
    for snr, least in ((14, 178), (10, 172), (8, 150)):
        sym, plain = call(20, rng, 0x84, 7, A)
        x = np.concatenate([(rng.standard_normal(14400) * 700).astype(np.int16), wire(sym, snr, rng), (rng.standard_normal(12000) * 700).astype(np.int16)])
        f, s = hear(x, K)
        same = lambda p, q: bin(int.from_bytes(p, 'big') ^ int.from_bytes(q, 'big')).count('1')
        near = sum(min((same(p, q) for q in f), default=88) <= 4 for p in plain)
        check(near >= least * 2, 'SNR %d dB a sample: %d of 360 frames right to 4 bits of 88, %d played' % (snr, near, len(f)))
    # two calls: another key, then a clear one
    B2 = rng.bytes(5)
    c1, p1 = call(4, rng, 0x84, 7, A)
    c2, p2 = call(4, rng, 0xAA, 9, B2)
    c3, p3 = call(4, rng)
    f, s = hear(at_times(10, ((.6, c1), (3.6, c2), (6.6, c3)), rng), K + [(0xAA, 9, B2)])
    check(min(count(p, f) for p in (p1, p2, p3)) >= 70, 'three calls, AES-256, ADP and clear: %d, %d and %d of 72 each' % tuple(count(p, f) for p in (p1, p2, p3)))

    keys_test(rng, (0x84, 32), (0x81, 8), 1, (0xAA, '0102030405', '0f1e2d3c4b', '0f1e2d3c4b'))
    # ---- following a control channel
    CC, V1 = 85102500, 85103750
    grant = lambda tg, opts: tsbk(0x00, [opts] + b(0x1005, 2) + b(tg, 2) + b(55, 3), 1)
    c1, p1 = call(12, rng, 0x84, 7, A)
    out = []
    while len(out) < 4800 * 11:
        t = len(out) / 4800
        out += frame(0x2A5, 7, [d for m in [IDEN, NET, grant(1001, 0x44) if 1 <= t < 9 else OTHER] for d in coded(m)])
    control, voice = wire(out, 25, rng), at_times(11, ((1.05, c1), (6, c1)), rng)
    for keys, what in ((K, 'its key there'), ([(0x84, 8, A)], 'only another key there'), ([], 'no keys')):
        fresh()
        L.sim_new(10, 9, 0)
        signal(L, CC, control)
        signal(L, V1, voice)
        L.sim_open(CC, -1)
        for alg, kid, key in keys:
            cmd('k+ %X %X %s' % (alg, kid, key.hex()))
        L.sim_press(L.sim_key(3))
        on = []
        for t in range(500, 10800, 100):
            L.sim_run(t)
            on.append(state(L)['tuned'] == V1)
        f, _ = got()
        L.sim_end()
        n = count(p1, f)
        ok = n >= .95 * len(p1) if keys == K else not f and sum(on) <= (12 if keys else 0)
        check(ok, 'an encrypted call granted, %s: %d of %d frames, on its channel %.1f s' % (what, n, len(p1), sum(on) / 10))
    # ---- as a mode of the main screen, the keys as they were kept
    fresh()
    L.sim_new(10, 9, 0)
    x = at_times(5, ((.6, c1),), rng)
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
    f, _ = got()
    L.sim_end()
    check(count(p1, f) >= .9 * len(p1), 'as the mode of the main screen: %d of %d frames' % (count(p1, f), len(p1)))
    # ---- the voice itself (voice.c, mbelib): an encrypted frame with its key stream sounds as the clear one, sample for sample
    d = os.path.join(APPS, 'p25e')
    so = os.path.join(OUT, 'p25e_voice' + ('.dll' if os.name == 'nt' else '.so'))
    subprocess.run(['gcc', '-std=gnu11', '-O2', '-w', '-shared', '-fPIC', '-I', d, '-o', so] + [os.path.join(d, f) for f in ('voice.c', 'mbe_mbelib.c', 'mbe_imbe7200x4400.c', 'mbe_ecc.c')], check=True)
    sound = []
    base = [rng.bytes(11) for _ in range(60)]
    for sealed in (0, 1, 2):                                 # clear; encrypted with its key; with a wrong one
        shutil.copy(so, so + str(sealed))                    # its noise goes on from call to call: a copy each
        V = ctypes.CDLL(so + str(sealed))
        room, pcm = (ctypes.c_uint64 * 600)(), b''
        V.VOICE_Reset(room)
        for f in base:
            ks = rng.bytes(11)
            sent = bytes(x ^ y for x, y in zip(f, ks)) if sealed else f
            o = (ctypes.c_int16 * 160)()
            V.VOICE_Frame(PACK(imbe(BITS(sent))), ks if sealed == 1 else rng.bytes(11) if sealed else None, o)
            pcm += bytes(o)
        sound.append(pcm)
    check(sound[0] == sound[1] != sound[2] and any(sound[0]), 'the sound of 60 encrypted frames with their key is the clear call\'s, sample for sample')
    print('p25e_app_host: ' + ('all passed' if not bad else '%d FAILED' % bad))
    sys.exit(bad != 0)
