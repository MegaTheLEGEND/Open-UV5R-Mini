#!/usr/bin/env python3
"""The P25-P2 app (UV-5R-Mini-Apps, or UV5R_APPS) in voice_app_host.py's made-up radio: a site's control channel of either kind, and calls on
its Phase 2 channels, some at the same time in the two halves of one channel. It must go to each, play its voice frames bit for bit, come back, and
pass over encrypted and Phase 1 calls. Made-up signals (p25p2_host.py, p25_host.py). python tests/p25p2_app_host.py"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import p25p2_host as P2                                       # leaves by itself without the app
src = open(os.path.join(HERE, 'voice_app_host.py'), encoding='utf8').read()
exec(src[:src.index("\nL = build('p25'")])
tsbk, b, IDEN, NET, TDMA, OTHER = (G[n] for n in ('tsbk', 'b', 'IDEN', 'NET', 'TDMA', 'OTHER'))
STUB = STUB.replace('int %(v)s_Frame', 'void %(v)s_Frame').replace('pass(voice_ms); return 0; }', 'pass(voice_ms); }') + '''
EXPORT void sim_site(uint32_t *o) { o[0] = s_way; o[1] = gP25.wacn; o[2] = gP25.sys; o[3] = s_nac; o[4] = s_nenc; o[5] = s_nold; o[6] = s_nlog; o[7] = s_log[0].tg; o[8] = s_log[0].src; o[9] = gP25.msgs; }
EXPORT void sim_way(uint32_t w) { s_way = (uint8_t)w; }
'''
L = build('p25p2', 'VOICE', 7, ('p2rx.c', 'dvrx.c', 'dvfec.c', 'amend.c', 'c4fm.c', 'tsbk.c'))
rng = np.random.default_rng(8)
CC, V1 = 85101250, 85103125                                  # V1: channels 4 (its first half) and 5 (its second) of the TDMA band


def site():
    o = (ctypes.c_uint32 * 10)()
    L.sim_site(o)
    return dict(zip(('way', 'wacn', 'sys', 'nac', 'enc', 'phase1', 'calls', 'tg', 'src', 'msgs'), o))


def grant(ch, tg, opts=4, who=55):
    return [opts] + b(ch, 2) + b(tg, 2) + b(who, 3)


def control1(secs, words):                                   # Phase 1's; words: (from s, to s, a grant's 8 bytes)
    out = []
    while len(out) < 4800 * secs:
        t = len(out) / 4800
        now = [tsbk(0, m, 1) for a, z, m in words if a <= t < z]
        out += frame(0x2A5, 7, [d for m in [IDEN if len(out) // 720 % 2 else TDMA, NET, now[len(out) // 720 % len(now)] if now else OTHER] for d in coded(m)])
    return wire(out, 25, rng)


def lcch(msg):                                               # Phase 2's own control channel: a message not scrambled, with a CRC-16
    x = [v for c in [0x1C] + list(msg) + [8] * 20 for v in P2.bits_of(c, 8)][:164]
    c = 0
    for v in x + [0] * 16:
        c = c << 1 | v
        if c >> 16:
            c ^= 0x11021
    x += [c >> (15 - i) & 1 ^ 1 for i in range(16)]
    whole = [int(v) for v in rng.integers(0, 2, 320)]
    for i, v in zip([i for i in range(2, 318) if i not in (74, 75, 244, 245)], x):
        whole[i] = v
    P2.WORD['LCCH-U'] = 0xD1
    return P2.burst('LCCH-U', msg=whole)


def control2(secs, words):
    raw = 3 << 60 | 3 << 56 | 100 << 32 | (851 * 10 ** 6 + 6250) // 5
    iden, net = [0x73] + b(raw, 8), [0x7B, 0] + b(0xABCDE << 12 | 0x123, 4) + b(0x3000, 2) + [0x70] + b(0x2A5, 2)
    old = [0x7D] + b(1 << 60 | 100 << 51 | 50 << 32 | (851 * 10 ** 6 + 6250) // 5, 8)
    one = []
    for k in range(int(secs / .06)):
        now = [m for a, z, m in words if a <= k * .06 < z]
        one.append(lcch((iden if k % 2 else old) if k % 3 == 0 else net if k % 3 == 1 or not now else [0x40] + now[k // 3 % len(now)]))
    return P2.air(P2.site(one, [], rng), 25, rng, lead=0)


def at(secs, parts):
    x = (rng.standard_normal(int(secs * 24000)) * 700).astype(np.int16)
    for t, bursts in parts:
        w = P2.air(P2.site(*bursts, rng), 25, rng, lead=0)
        x[int(t * 24000):int(t * 24000) + len(w)] = w[:len(x) - int(t * 24000)]
    return x


pack = lambda v: [bytes(int(''.join(map(str, (f + (0,) * 7)[i:i + 8])), 2) for i in range(0, 56, 8)) for f in v]
a, va = P2.call(1001, 111, 10, rng)                          # 3.6 s
c, vc = P2.call(2002, 222, 10, rng)
e, ve = P2.call(3003, 333, 10, rng, alg=0x84)
other, vo = P2.call(9009, 999, 12, rng)
words = ((3.0, 3.6, grant(0x3004, 1001)), (9.0, 9.6, grant(0x3005, 2002)), (15.0, 15.4, grant(0x3004, 3003, 0x44)),
         (16.0, 17.5, grant(0x3004, 3003)), (22, 22.5, grant(0x1005, 4004)))
voice = at(26, ((3.1, (a, other)), (9.1, (other, c)), (16.1, (e, other))))
for kind, control in (('Phase 1', control1), ('Phase 2', control2)):
    x = control(26, words)
    for turn in (4, 25, 60):
        L.sim_new(turn, 9, 0)
        signal(L, CC, x)
        signal(L, V1, voice)
        L.sim_way(1 if control is control1 else 2)
        gone = []
        L.sim_open(CC, -1)
        L.sim_way(1 if control is control1 else 2)
        L.sim_press(L.sim_menu())
        for t in range(500, 25500, 500):
            L.sim_run(t)
            gone.append(state(L)['tuned'] == V1)
        s, w = state(L), site()
        n1, n2, ne, no = (played(L, pack(v), 7) for v in (va, vc, ve, vo))
        L.sim_end()
        check(n1 >= .9 * len(va) and n2 >= .9 * len(vc) and not no and s['tuned'] == CC and s['dry'] <= 20 and not s['lost'] and not s['hiss'] and
              (w['wacn'], w['sys'], w['nac']) == P2.NET and w['phase1'] and w['enc'] >= 1 and ne <= 18,
              'control channel of %s, a turn %d ms: %d of %d and %d of %d voice frames, %d of the other call\'s, %d encrypted ones; %d passed over; the '
              'speaker dry %d ms; back: %s' % (kind, turn, n1, len(va), n2, len(vc), no, ne, w['enc'], s['dry'], s['tuned'] == CC))
# which way the control channel is sent is found out
for kind, x, way in (('Phase 1', control1(12, ()), 1), ('Phase 1 upside down', -control1(12, ()), 1), ('Phase 2', control2(12, ()), 2)):
    L.sim_new(10, 9, 0)
    signal(L, CC, x)
    L.sim_open(CC, -1)
    L.sim_press(L.sim_menu())
    L.sim_run(6000)
    w = site()
    L.sim_end()
    check(w['way'] == way and (w['wacn'], w['sys'], w['nac']) == P2.NET, 'a control channel of %s found by itself in 6 s: %d messages' % (kind, w['msgs']))
rec = os.environ.get('P2_REC')                               # a recording of a real one (96 kHz), if there is one: not kept here
if rec:
    from scipy.io import wavfile
    from scipy.signal import resample_poly
    y = resample_poly(wavfile.read(rec)[1].astype(float), 1, 4)
    y = np.tile(np.clip(y * 1200 / y.std(), -32000, 32000).astype(np.int16), 3)
    L.sim_new(10, 9, 0)
    signal(L, CC, y)
    L.sim_open(CC, -1)
    L.sim_press(L.sim_menu())
    L.sim_run(15000)
    w = site()
    L.sim_end()
    check(w['way'] == 2 and w['wacn'] and w['msgs'] > 50, 'the recording: %d messages, the site\'s numbers %s' % (w['msgs'], 'read' if w['wacn'] else 'not read'))
print('p25p2_app_host: ' + ('all passed' if not bad else '%d FAILED' % bad))
sys.exit(bad != 0)
