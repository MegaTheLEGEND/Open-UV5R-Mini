#!/usr/bin/env python3
"""The P25, DMR and NXDN apps themselves (UV-5R-Mini-Apps, or UV5R_APPS) on the PC in a made-up radio that keeps time: the wire brings 24 samples
a ms whatever the app does, making a voice frame takes 9 ms (as on a radio at 160 MHz), the DAC plays 8 samples a ms out of its queue
of 512, a turn of the main loop takes as long as said, and the squelch mutes the chip's audio now and then as the radio's does.
Counted: the voice frames that reach the vocoder, those dropped, and how long the speaker ran dry in the middle of a call. P25 also
follows a control channel's grants. python tests/voice_app_host.py
Add --rx-audio with the companion DMR app to run the same call on INTERNAL."""
import ctypes, os, subprocess, sys
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
APPS = os.environ.get('UV5R_APPS') or os.path.join(os.path.dirname(ROOT), 'UV-5R-Mini-Apps')
OUT = os.path.join(ROOT, 'build', 'host_voice', str(sum(APPS.encode())))   # runs on two folders at once keep apart
os.makedirs(OUT, exist_ok=True)
if os.name == 'nt' and os.path.isdir('C:/msys64/mingw64/bin'):
    os.add_dll_directory('C:/msys64/mingw64/bin')

STUB = r'''
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include "app/userapp.h"
#ifdef _WIN32
#define EXPORT __declspec(dllexport)
#else
#define EXPORT
#endif
#include "app/monitor.h"
#include "driver/bk4819.h"
#include "driver/system.h"
#include "platform/jl_sdk/fmrx.h"
#include "store/channels.h"
#include "app/appdata.h"
extern bool (*gMonApp)(const char *s);
void MON_Line(const char *s);
#include "%(app)s"
bool (*gMonApp)(const char *s);
uint32_t gAppMode, gAppsUptimeMs;
EXPORT uint32_t gAppModeIdx;
__typeof__(gVfo) gVfo;
static uint32_t sq_from = ~0u - 999u, sq_to = ~0u - 999u, T, tuned, mute_every, turn, voice_ms, nsig, stops, amp, hiss;     /* T: ms */
static uint16_t regs[128];
static struct { uint32_t f; const int16_t *x; uint32_t n; } sig[4];
static WireTap_t wtap;
static void (*bg)(bool);
EXPORT uint32_t dq, dry, run, frames, dac_on, played;                         /* the DAC's queue; ms it ran dry between two sounds */
EXPORT uint8_t heard[8192][18];
static void ms1(void)
{
	int16_t b[24];
	int i = -1;
	for (unsigned k = 0; k < nsig; k++) if (sig[k].f == tuned) i = (int)k;
	T++;
	gAppsUptimeMs++;
	if (T == sq_from + 30u) regs[0x47] = 0x6140;                         /* the radio's squelch opens for the signal, */
	if (T == sq_to + 150u) regs[0x47] = 0x6040;
	if (mute_every && T %% mute_every == 0) regs[0x47] = 0x6040;         /* and cuts it now and then for 100 ms */
	if (mute_every && T %% mute_every == 100u && T > sq_from + 30u && T < sq_to) regs[0x47] = 0x6140;
	for (unsigned k = 0; k < 24; k++) {
		uint32_t at = T * 24u + k;
		b[k] = (regs[0x47] & 0x0F00) != 0x0100 ? -600 : i >= 0 && at < sig[i].n ? sig[i].x[at] : (int16_t)(rand() %% 4000 - 2000);
	}
	if (wtap) wtap(b, 24);
	hiss += amp && !dac_on;                                             /* the speaker on and no voice for it */
	if (dac_on) {
		if (dq >= 8u) { dq -= 8u; played += 8u; if (run && run < 1000u) dry += run; run = 0; }
		else if (played) run++;
	}
}
static void pass(uint32_t ms) { while (ms--) ms1(); }
void MON_Line(const char *s) { (void)s; }
void RADIO_ProbeBegin(void) {} void RADIO_ProbeEnd(void) {} void RADIO_Apply(void) { regs[0x47] = 0x6040; }
void RADIO_ProbeListen(uint32_t f) { if (f) tuned = f; regs[0x47] = f ? 0x6140 : 0x6040; amp = f != 0; }
uint16_t BK4819_ReadRegister(uint8_t r) { return r == 0x67 ? 160 : r == 0x30 ? 0xBFF1 : regs[r & 127]; }
RadioState_t RADIO_State(void) { return RADIO_RX; }                     /* so the app looks for its wire (wirecheck.h) before it listens */
void SYSTEM_DelayMs(uint32_t ms)                                        /* that look: its samples come, the time of the made-up calls does not move */
{
	uint32_t t = T, up = gAppsUptimeMs;
	while (ms--) ms1();
	T = t; gAppsUptimeMs = up;
}
void BK4819_WriteRegister(uint8_t r, uint16_t v) { regs[r & 127] = v; }
EXPORT uint32_t use_internal = RX_PHONE, pc6, pcm, captures;
static bool internal(void) { return true; }
static bool sim_rx_open(const char *n, bool v) { (void)n; return v; }
static bool sim_rx_start(WireTap_t t) { captures++; if (wtap || use_internal == 2) return false; wtap = t; return true; }
bool WIRE_Start(WireTap_t t) { pc6++; if (wtap) return false; wtap = t; return true; }
void WIRE_Stop(void) { wtap = 0; stops++; }
bool AUDIO_On(void) { return RX_PHONE; }
EXPORT bool WIRE_On(void) { return wtap != 0; }
uint32_t WIRE_Filled(void) { return 0; }
uint32_t SYSTEM_Raw(void) { static uint32_t spin, was; if (was != T) { was = T; spin = 0; } if (++spin > 200000u) ms1(); return T * 375u; }
uint32_t SYSTEM_TicksPerSec(void) { return 375000u; }
void SYSTEM_WatchdogClear(void) { if (turn) pass(1); }                 /* the app's own loops */
bool FMRX_PcmStart(void) { pcm++; dac_on = 1; dq = 0; run = played = 0; return true; }
uint32_t FMRX_PcmPut(const int16_t *x, uint32_t n) { (void)x; if (n > 512u - dq) n = 512u - dq; dq += n; return n; }
uint32_t FMRX_PcmQueued(void) { return dq; }
void FMRX_PcmStop(void) { dac_on = 0; dq = run = played = 0; }
int CHANNEL_Next(int n, int d) { (void)n; (void)d; return -1; }
bool CHANNEL_Load(uint16_t n, Channel_t *c) { (void)n; (void)c; return false; }
void APP_HoldSaves(bool on) { (void)on; } void APP_OwnSide(void) {} void APP_Step(int d) { (void)d; }
void APP_ModeSay(const char *t, uint16_t c) { (void)c; (void)t; }
bool APP_Background(void (*t)(bool)) { bg = t; return true; }
void ST7735S_FillRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint16_t c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
void UI_TitleBar(const char *a, const char *b) { (void)a; (void)b; }
uint8_t UI_PrintPadded(const char *t, uint8_t x, uint8_t y, uint16_t c, uint16_t bg, uint8_t n) { (void)t; (void)y; (void)x; (void)c; (void)bg; (void)n; return 0; }
char *APPS_PutInt(char *o, int v) { return o + sprintf(o, "%%d", v); }
/* the app's own bytes, as app/appdata.c keeps them */
EXPORT uint32_t kept_key, kept_n, kept_saves, kept_none;
EXPORT uint8_t kept[256];
static uint32_t st_load(uint32_t key, void *b, uint32_t n) { if (!kept_n || key != kept_key) return 0; if (n > kept_n) n = kept_n; memcpy(b, kept, n); return n; }
static uint32_t st_save(uint32_t key, const void *b, uint32_t n) { kept_key = key; kept_n = n; memcpy(kept, b, n); kept_saves++; return n; }
const void *SYS_Feature(uint16_t id, uint16_t rev)
{
	static const StorageFeature_t st = { sizeof st, 1, st_load, st_save, 0 };
	static const RxAudioFeature_t rx = { sizeof rx, 2, sim_rx_start, internal, sim_rx_open };
	if (id == SYS_FEATURE_RX_AUDIO && rev == 2 && use_internal)
		return &rx;
	return id == SYS_FEATURE_STORE && !kept_none ? &st : 0;
}
EXPORT uint8_t flash[0x100000];                                      /* the apps' area of the external flash, 0x100000 on */
void EXTFLASH_Read(uint32_t a, uint8_t *b, uint32_t n) { for (; n--; a++) *b++ = a >= 0x100000u && a < 0x200000u ? flash[a - 0x100000u] : 0xFF; }
EXPORT int sim_press(int k) { return key((KEY_Code_t)k); }
EXPORT int sim_key7(void) { return KEY_7; }
EXPORT int sim_key8(void) { return KEY_8; }
EXPORT uint32_t sim_reg(uint32_t r) { return regs[r & 127]; }
EXPORT void sim_setreg(uint32_t r, uint32_t v) { regs[r & 127] = (uint16_t)v; }
void %(v)s_Reset(void *room) { (void)room; }
int %(v)s_Frame(const uint8_t *bits, int16_t *out) { (void)out; if (frames < 8192u) memcpy(heard[frames], bits, %(n)d); frames++; pass(voice_ms); return 0; }
EXPORT void sim_new(uint32_t turn_ms, uint32_t vms, uint32_t mute) { nsig = 0; T = 0; turn = turn_ms; voice_ms = vms; mute_every = mute; dry = run = frames = dac_on = dq = played = stops = amp = hiss = 0; srand(1); }
EXPORT void sim_signal(uint32_t f, const int16_t *x, uint32_t n) { sig[nsig].f = f; sig[nsig].x = x; sig[nsig].n = n; nsig++; }
EXPORT void sim_squelch(uint32_t from, uint32_t to) { sq_from = from; sq_to = to; }
EXPORT void sim_mode(uint32_t f) { gVfo.freq = tuned = f; gAppMode = f; regs[0x47] = 0x6040; enter(); leave(); gAppMode = 0; }
EXPORT void sim_open(uint32_t f, int k) { gVfo.freq = f; enter(); tick(true); if (k >= 0) key((KEY_Code_t)k); }
EXPORT void sim_run(uint32_t until) { while (T < until) { if (bg) bg(true); else tick(false); pass(turn); } }
EXPORT void sim_end(void) { if (bg) { bg(false); bg = 0; } else leave(); }
EXPORT void sim_hold(uint32_t m) { pass(m); }                         /* the main loop held up for once */
EXPORT int sim_key3(void) { return KEY_3; }
EXPORT int sim_key(int d) { static const uint8_t K[] = { KEY_0, KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_6, KEY_7, KEY_8, KEY_9 }; return K[d]; }
EXPORT int sim_menu(void) { return KEY_ACT_MENU; }
EXPORT void sim_state(uint32_t *o) { o[0] = frames; o[1] = s_vlost; o[2] = dry; o[3] = tuned; o[4] = dac_on; o[5] = T; o[6] = stops; o[7] = hiss; }
'''


# RX_PHONE=1: a radio without the wire, on the internal input, and Listen on: the voice comes as with the wire, and goes to the phone
STUB = '#define RX_PHONE %d\n' % (os.environ.get('RX_PHONE') == '1') + STUB


def build(app, v, n, srcs):
    d = os.path.join(APPS, app)
    stub = os.path.join(OUT, app + '_stub.c')
    text = STUB % {'app': app + '.c', 'v': v, 'n': n}
    if app == 'dmr':
        text += 'EXPORT unsigned sim_lc(void) { return gDmr.lc_ok; }\n'
    if app == 'nxdn':                                        # as after a scan: the channel known, key 3
        text += '''EXPORT void sim_trunk(uint32_t cc, int ch, uint32_t f)
{ map_put((uint16_t)ch, f); s_nh = 1; s_hit[0].f = cc; s_hit[0].inv = false; key(KEY_3); }
'''
    open(stub, 'w').write(text)
    dll = os.path.join(OUT, app + ('.dll' if os.name == 'nt' else '.so'))
    env = dict(os.environ, PATH=os.environ['PATH'] + os.pathsep + r'C:\msys64\mingw64\bin')
    subprocess.run(['gcc', '-std=gnu11', '-O2', '-w', '-shared', '-fPIC', '-I', d, '-I', os.path.join(ROOT, 'src'), '-o', dll, stub]
                   + [os.path.join(d, f) for f in srcs], check=True, env=env)
    return ctypes.CDLL(dll)


bad = 0


def check(ok, what):
    global bad
    bad += not ok
    print(('ok    ' if ok else 'FAIL  ') + what, flush=True)


def state(L):
    o = (ctypes.c_uint32 * 8)()
    L.sim_state(o)
    return dict(zip(('frames', 'lost', 'dry', 'tuned', 'dac', 'ms', 'stops', 'hiss'), o))


def played(L, sent, size):
    """how many of the frames sent reached the vocoder, bit for bit"""
    n = ctypes.c_uint32.in_dll(L, 'frames').value
    H = (ctypes.c_uint8 * 18 * 8192).in_dll(L, 'heard')
    got = {bytes(H[i][:size]) for i in range(min(n, 8192))}
    return sum(f in got for f in sent)


KEEP = []


def signal(L, f, x):
    KEEP.append(x)
    L.sim_signal(f, x.ctypes.data_as(ctypes.c_void_p), len(x))


TURNS = ((4, 0), (25, 0), (75, 0), (4, 700), (25, 700))

# ---- P25
src = open(os.path.join(HERE, 'p25_host.py')).read()
G = {}
exec('import numpy as np, random\nfrom scipy import signal\n' + src[src.index('def crc(d)'):src.index('def run(x)')], G)
frame, wire, coded, voice_frame = G['frame'], G['wire'], G['coded'], G['voice_frame']
VOICE = (112, 256, 440, 624, 808, 992, 1176, 1360, 1536)
WORDS = (400, 584, 768, 952, 1136, 1320)
HAM = (14, 13, 11, 7, 3, 12)


def ldu(k, rng, tg=1001, src_id=1234567, alg=0x80):
    bits = [0] * 1680
    sent = []
    for v in VOICE:
        b = voice_frame(rng)
        bits[v:v + 144] = b
        sent.append(bytes(int(''.join(map(str, b[i:i + 8])), 2) for i in range(0, 144, 8)))
    lc = bytes([0, 0, 0, 0]) + tg.to_bytes(2, 'big') + src_id.to_bytes(3, 'big') if k % 2 == 0 else bytes(9) + bytes([alg, 0, 0])
    v = [int(c) for c in ''.join(format(x, '08b') for x in lc)]
    v += [0] * (144 - len(v))
    for i in range(24):
        d, s = v[6 * i:6 * i + 6], 0
        for j in range(6):
            s ^= HAM[j] * d[j]
        at = WORDS[i // 4] + i % 4 * 10
        bits[at:at + 10] = d + [s >> 3 & 1, s >> 2 & 1, s >> 1 & 1, s & 1]
    return frame(0x2A5, 5 if k % 2 == 0 else 10, [bits[i] << 1 | bits[i + 1] for i in range(112, 1680, 2)]), sent


def p25_call(n, rng, tg=1001, alg=0x80):
    sym, sent = [], []
    for k in range(n):
        s, v = ldu(k, rng, tg, alg=alg)
        sym += s
        sent += v
    return sym + frame(0x2A5, 3, []), sent


def at_times(secs, parts, rng):
    """secs of the wire: noise, and at each time (s) of parts its symbols as sent"""
    x = (rng.standard_normal(int(secs * 24000)) * 700).astype(np.int16)
    for t, sym in parts:
        w = wire(sym, 25, rng)
        x[int(t * 24000):int(t * 24000) + len(w)] = w[:len(x) - int(t * 24000)]
    return x


L = build('p25', 'VOICE', 18, ('c4fm.c', 'tsbk.c'))
rng = np.random.default_rng(5)
one, sent1 = p25_call(44, rng)                               # 7.9 s
two, sent2 = p25_call(12, rng)
x = at_times(15, ((1.0, one), (11.0, two)), rng)
sent = sent1 + sent2
for turn, mute in TURNS:
    L.sim_new(turn, 9, mute)
    signal(L, 45000000, x)
    L.sim_squelch(1000, 13200)
    L.sim_mode(45000000)
    L.sim_run(14900)
    s, n = state(L), played(L, sent, 18)
    L.sim_end()
    need = 0.98 if not mute else 0.75                    # muted, up to a turn of the signal is gone
    check(n >= need * len(sent) and not s['lost'] and s['dry'] <= (60 if turn > 60 else 20 if not mute else 400) and not s['dac'],
          'P25 mode, a turn %d ms%s: %d of %d voice frames made into sound, %d dropped, the speaker dry %d ms, off after the call: %s' %
          (turn, ', the squelch mutes every %d ms' % mute if mute else '', n, len(sent), s['lost'], s['dry'], not s['dac']))

CC, V1, V2 = 85102500, 85103750, 85105000
IDEN, NET, TDMA, OTHER, tsbk, b = (G[n] for n in ('IDEN', 'NET', 'TDMA', 'OTHER', 'tsbk', 'b'))
GRANT = tsbk(0x00, [0x04] + b(0x1005, 2) + b(1001, 2) + b(1234567, 3), 1)
grant2 = tsbk(0x00, [0x04] + b(0x1007, 2) + b(1002, 2) + b(55, 3), 1)
quiet = [d for m in (IDEN, NET, OTHER) for d in coded(m)]
control = []
while len(control) < 4800 * 16:
    t = len(control) / 4800
    last = GRANT if 2.0 <= t < 2.3 else grant2 if 11.0 <= t < 13.0 else None
    control += frame(0x2A5, 7, [d for m in (IDEN, NET, last) for d in coded(m)] if last else quiet)
for turn in (4, 25):
    L.sim_new(turn, 9, 0)
    signal(L, CC, wire(control, 25, rng))
    signal(L, V1, at_times(16, ((2.05, one),), rng))
    signal(L, V2, at_times(16, ((11.05, two),), rng))
    L.sim_open(CC, L.sim_key3())
    L.sim_run(5000)
    on = state(L)['tuned'] == V1
    L.sim_run(15800)
    s, n1, n2 = state(L), played(L, sent1, 18), played(L, sent2, 18)
    L.sim_end()
    check(on and n1 >= 0.96 * len(sent1) and n2 >= 0.7 * len(sent2) and s['tuned'] == CC and s['dry'] <= 20 and not s['lost'] and not s['hiss'],
          'P25 follows two calls, a turn %d ms: %d of %d and %d of %d voice frames, the speaker dry %d ms, back on the control channel: %s' %
          (turn, n1, len(sent1), n2, len(sent2), s['dry'], s['tuned'] == CC))

# which calls it goes to: encrypted ones, Phase 2 channels, one talkgroup held (key 5), one skipped (key 6)
def grant(ch, tg, opts=0x04):
    return tsbk(0x00, [opts] + b(ch, 2) + b(tg, 2) + b(55, 3), 1)


def update(ch, tg):
    return tsbk(0x02, b(ch, 2) + b(tg, 2) + b(ch, 2) + b(tg, 2), 1)


def follow(secs, words, voice, keys=(), turn=10):
    """words: (from s, to s, message) on the control channel; voice: {channel's frequency: ((at s, symbols), ...)}; keys: (at s, digit).
    -> what it was tuned to, every 50 ms"""
    out = []
    while len(out) < 4800 * secs:
        t = len(out) / 4800
        now = [m for a, z, m in words if a <= t < z]
        out += frame(0x2A5, 7, [d for m in [IDEN, NET, now[len(out) // 720 % len(now)] if now else OTHER] for d in coded(m)])
    L.sim_new(turn, 9, 0)
    signal(L, CC, wire(out, 25, rng))
    for f, parts in voice.items():
        signal(L, f, at_times(secs, parts, rng))
    L.sim_open(CC, L.sim_key(3))
    on, keys = [], list(keys)
    for k in range(0, int(secs * 20) - 2):
        while keys and keys[0][0] * 20 <= k:
            L.sim_press(L.sim_key(keys.pop(0)[1]))
        L.sim_run(k * 50 + 50)
        on.append(state(L)['tuned'])
    s = state(L)
    L.sim_end()
    return on, s


at = lambda on, t: on[int(t * 20)]
E1, E2 = p25_call(16, rng, 1001, 0x84)[0], p25_call(16, rng, 1002)[0]                  # 2.9 s each; 0x84: AES-256
on, s = follow(11, ((1, 6, grant(0x1005, 1001, 0x44)), (5, 5.4, grant(0x1007, 1002))), {V1: ((1.1, E1),), V2: ((5.1, E2),)})
check(V1 not in on and at(on, 6) == V2 and on[-1] == CC, 'P25 passes over a grant that says encrypted, and takes the clear one after it')
on, s = follow(14, ((1, 13, update(0x1005, 1001)),), {V1: ((1.0, E1), (4.0, E1), (7.0, E1), (10.0, E1))})
n = on.count(V1) / 20
check(at(on, 1.6) == V1 and n < 1.8 and at(on, 4) == CC and on[-1] == CC and not s['dac'],
      'P25 leaves a call that turns out encrypted, and does not go back while it goes on: %.1f s there of 12' % n)
on, s = follow(6, ((0.2, 5.8, TDMA), (1, 5, grant(0x3005, 1001))), {V1: ((1.1, E2),)})
check(set(on) == {CC}, 'P25 stays on the control channel for a Phase 2 channel')
W = ((1, 1.4, grant(0x1005, 1001)), (4.6, 5.0, grant(0x1007, 1002)), (9, 9.4, grant(0x1007, 1002)), (9, 9.4, grant(0x1005, 1001)))
A1, A2 = p25_call(12, rng, 1001)[0], p25_call(12, rng, 1002)[0]                         # 2.2 s
V = {V1: ((1.1, A1), (9.1, A1)), V2: ((4.7, A2), (9.1, A2))}
on, s = follow(13, W, V, ((2, 5),))
check(at(on, 2) == V1 and V2 not in on and at(on, 10) == V1 and on[-1] == CC, 'P25 holds a talkgroup with 5: the other one is not taken')
on, s = follow(13, W, V, ((2, 5), (3.8, 5)))
check(at(on, 5.4) == V2, 'P25 lets it go with 5 again')
on, s = follow(13, W, V, ((2, 6),))
check(at(on, 1.9) == V1 and at(on, 2.4) == CC and at(on, 5.4) == V2 and at(on, 10) == V2 and on[-1] == CC, 'P25 skips a talkgroup with 6: off it at once, and not back to it')

# ---- DMR
src = open(os.path.join(HERE, 'dmr_host.py')).read()
D = {}
exec('import numpy as np\n' + src[src.index('def bits_of'):src.index('room = (ctypes.c_uint64')], D)
L = build('dmr', 'AVOICE', 8, ('dmrrx.c', 'dmrdata.c', 'amend.c'))
rng = np.random.default_rng(6)
a, va = D['call'](3141592, 91, 1, 20, rng)                   # 7.2 s on slot 1, the other slot idle
c, vc = D['call'](262, 91, 1, 6, rng)
packs = [bytes(int(''.join(map(str, (D['READ'][tuple(v)] + (0,) * 15)[i:i + 8])), 2) for i in range(0, 56, 8)) for v in va + vc]
w = D['air'](D['base_station']([None] * 4 + a + [None] * 50 + c + [None] * 30, [], rng, 1), 25, rng)
x = np.concatenate([(rng.standard_normal(12000) * 700).astype(np.int16), w])
if '--rx-audio' in sys.argv:
    L.WIRE_On.restype = ctypes.c_bool
    counts = [ctypes.c_uint32.in_dll(L, n) for n in ('pc6', 'pcm', 'captures')]
    selection = ctypes.c_uint32.in_dll(L, 'use_internal')
    for busy in (True, False):
        selection.value = 2 if busy else 1
        for counter in counts:
            counter.value = 0
        L.sim_new(4, 9, 0)
        signal(L, 45000000, x)
        L.sim_squelch(500, len(x) // 24)
        L.sim_open(45000000, L.sim_menu())
        L.sim_run(len(x) // 24 + 500)
        pc6, pcm, captures = (c.value for c in counts)
        check(captures == 1 and not pc6 and not pcm and not state(L)['frames'] and (busy or L.sim_lc() > 0),
              'DMR INTERNAL%s, %d starts, %d link control blocks, %d PC6 and %d PCM starts' %
              (' busy' if busy else '', captures, L.sim_lc(), pc6, pcm))
        L.sim_end()
        check(not L.WIRE_On(), 'DMR released the sampler')
    selection.value = 0
for turn, mute in TURNS:
    L.sim_new(turn, 9, mute)
    signal(L, 45000000, x)
    L.sim_squelch(500, len(x) // 24)
    L.sim_mode(45000000)
    L.sim_run(len(x) // 24 + 1500)
    s, n = state(L), played(L, packs, 7)
    L.sim_end()
    need = 0.98 if not mute else 0.75
    check(n >= need * len(packs) and not s['lost'] and s['dry'] <= (60 if turn > 60 else 20 if not mute else 400) and not s['dac'],
          'DMR mode, a turn %d ms%s: %d of %d voice frames made into sound, %d dropped, the speaker dry %d ms, off after the call: %s' %
          (turn, ', the squelch mutes every %d ms' % mute if mute else '', n, len(packs), s['lost'], s['dry'], not s['dac']))
L.sim_new(25, 9, 0)
signal(L, 45000000, x)
L.sim_squelch(500, len(x) // 24)
L.sim_mode(45000000)
L.sim_run(3000)
L.sim_hold(150)                                              # longer than the decoder's ring (85 ms): the place in the call is kept
L.sim_run(len(x) // 24 + 1500)
n = played(L, packs, 7)
L.sim_end()
check(n >= len(packs) - 8, 'DMR mode, the main loop held up for 150 ms in a call: %d of %d voice frames' % (n, len(packs)))
# ---- NXDN: 48 and 96 as modes, an encrypted call, following a grant
src = open(os.path.join(HERE, 'nxdn_host.py')).read()
N = {}
exec('import numpy as np, os\nfrom scipy import signal\n__file__ = %r\n' % os.path.join(HERE, 'nxdn_host.py') + src[src.index('SCR = '):src.index('bad = 0')] + src[src.index('def crc16cac'):src.index('for sps, snr, need')], N)
SECRET = src[src.index('def superframe'):src.index('def air')].replace('def superframe', 'def secret').replace('dst & 255, 0x00, 0x00]', 'dst & 255, 0x40, 0x00]')
assert "0x40, 0x00]" in SECRET
exec(SECRET, N)
HALF = src[src.index('def superframe'):src.index('def air')].replace('def superframe', 'def half').replace('lich_bits(rfct, 2, 3, 1)', 'lich_bits(rfct, 2, 0 if k % 2 else 3, 1)')
HALF = HALF.replace('        voices += [', '        voices += [] if k % 2 else [')   # NXDN96: a frame is 40 ms, so 80 ms of voice is in every other one
exec(HALF, N)
L = build('nxdn', 'AVOICE', 8, ('nxdnrx.c', 'amend.c'))


def nx_call(n, rng, make='superframe'):
    sym, sent = [], []
    for _ in range(n):
        a, v = N[make](5, 1000, 200, rng, 2 if make == 'half' else 1)   # a conventional channel; a trunked one
        sym += a
        sent += [bytes(int(''.join(map(str, b[i:i + 8])), 2) for i in range(0, 56, 8)) for b in v]
    return sym, sent


def nx_at(secs, parts, rng, sps):
    x = (rng.standard_normal(int(secs * 24000)) * 700).astype(np.int16)
    for t, sym in parts:
        w = N['air'](sym, 25, rng, sps=sps)[:len(x) - int(t * 24000)]
        x[int(t * 24000):int(t * 24000) + len(w)] = w
    return x


for sps, name in ((10, 'NXDN48'), (5, 'NXDN96')):
    rng = np.random.default_rng(7)
    sym, sent = nx_call(18 if sps == 10 else 36, rng, 'superframe' if sps == 10 else 'half')        # 5.8 s
    x = nx_at(8, ((1.0, sym),), rng, sps)
    ctypes.c_uint32.in_dll(L, 'gAppModeIdx').value = sps == 5
    for turn, mute in TURNS:
        L.sim_new(turn, 9, mute)
        signal(L, 45000000, x)
        L.sim_squelch(1000, 6800)
        L.sim_mode(45000000)
        L.sim_run(7950)
        s, n = state(L), played(L, sent, 7)
        L.sim_end()
        need = 0.97 if not mute else 0.75
        check(n >= need * len(sent) and not s['lost'] and s['dry'] <= (60 if turn > 60 else 20 if not mute else 400) and not s['dac'],
              '%s mode, a turn %d ms%s: %d of %d voice frames made into sound, %d dropped, the speaker dry %d ms, off after the call: %s' %
              (name, turn, ', the squelch mutes every %d ms' % mute if mute else '', n, len(sent), s['lost'], s['dry'], not s['dac']))
ctypes.c_uint32.in_dll(L, 'gAppModeIdx').value = 0
rng = np.random.default_rng(8)
sym, sent = nx_call(12, rng, 'secret')
clear, sent2 = nx_call(6, rng)
L.sim_new(25, 9, 0)
signal(L, 45000000, nx_at(9, ((1.0, sym), (6.5, clear)), rng, 10))
L.sim_squelch(1000, 8500)
L.sim_mode(45000000)
L.sim_run(8950)
n, n2 = played(L, sent, 7), played(L, sent2, 7)
L.sim_end()
# (a call that starts out of noise: its first frame or two, four voice frames each, may be missed)
check(n <= 16 and n2 >= len(sent2) - 8, 'NXDN: %d of %d frames of an encrypted call heard (before it says so), %d of %d of the clear one after it' % (n, len(sent), n2, len(sent2)))
rng = np.random.default_rng(9)
sym, sent = nx_call(18, rng)
idle, go = [0] * 147, N['grant'](1000, 200, 100)
idle[2:8] = N['bits_of'](0x10, 6)
control = []
while len(control) < 2400 * 11:
    control += N['cac_frame'](go if 2.0 <= len(control) / 2400 < 2.3 else idle, rng)
V1 = 45100000
for turn in (4, 25):
    L.sim_new(turn, 9, 0)
    signal(L, 45000000, N['air'](control, 25, rng))
    signal(L, V1, nx_at(11, ((2.2, sym),), rng, 10))
    L.sim_open(45000000, -1)
    L.sim_trunk(45000000, 100, V1)
    L.sim_run(4000)
    on = state(L)['tuned'] == V1
    L.sim_run(7950)
    dry = state(L)['dry']                                    # to the call's end: a scrap of noise after it may be read as a frame
    L.sim_run(10500)
    s, n = dict(state(L), dry=dry), played(L, sent, 7)
    L.sim_end()
    check(on and n >= 0.93 * len(sent) and s['tuned'] == 45000000 and s['dry'] <= 20 and not s['lost'] and not s['hiss'],
          'NXDN follows a call, a turn %d ms: %d of %d voice frames, the speaker dry %d ms, back on the control channel: %s' %
          (turn, n, len(sent), s['dry'], s['tuned'] == 45000000))

# ---- the vocoder in a long call: a steady tone is as clean after two minutes as at the start, and hiss has no DC
TONE = r'''
#include "mbelib.h"
#ifdef _WIN32
__declspec(dllexport)
#endif
void synth(float *o, int frames, int unvoiced)
{
	static mbe_parms c, p, e;
	static mbe_noise z;
	mbe_useNoise(&z);
	mbe_initMbeParms(&c, &p, &e);
	for (int f = 0; f < frames; f++, o += 160) {
		c.w0 = 0.1f, c.L = 29;
		for (int l = 1; l <= 29; l++) c.Vl[l] = !unvoiced, c.Ml[l] = unvoiced || l == 25 ? 100 : 0;
		mbe_synthesizeSpeechf(o, &c, &p, 1);
		mbe_moveMbeParms(&c, &p);
	}
}
'''
for app in ('p25', 'dmr', 'nxdn'):
    c, so = os.path.join(OUT, 'tone_%s.c' % app), os.path.join(OUT, 'tone_%s.%s' % (app, 'dll' if os.name == 'nt' else 'so'))
    open(c, 'w').write(TONE)
    subprocess.run(['gcc', '-std=gnu11', '-O2', '-w', '-shared', '-fPIC', '-I', os.path.join(APPS, app), '-o', so, c,
                    os.path.join(APPS, app, 'mbe_mbelib.c')], check=True)
    V = ctypes.CDLL(so)
    y, h, db = np.zeros(6000 * 160, np.float32), np.zeros(500 * 160, np.float32), []
    V.synth(y.ctypes.data_as(ctypes.c_void_p), 6000, 0)
    V.synth(h.ctypes.data_as(ctypes.c_void_p), 500, 1)
    for at in (8000, len(y) - 8000):
        q = np.abs(np.fft.rfft(y[at:at + 8000] * np.hanning(8000))) ** 2
        m = int(q.argmax())
        db.append(10 * np.log10(q[m - 4:m + 5].sum() / (q.sum() - q[m - 4:m + 5].sum())))
    check(min(db) > 50 and abs(h.mean()) < 0.05 * h.std(), '%s vocoder: a tone %.0f dB over the noise after 1 s and %.0f dB after 2 minutes, '
          'DC %.0f %% of the hiss' % (app.upper(), db[0], db[1], 100 * abs(h.mean()) / h.std()))
print('voice_app_host: ' + ('all passed' if not bad else '%d failed' % bad))
sys.exit(bool(bad))
