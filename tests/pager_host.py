#!/usr/bin/env python3
"""PAGER (UV-5R-Mini-Apps, or UV5R_APPS) on the PC: POCSAG through a made-up FSK modem of the BK4819, no wire. The modem here does what is
known of the chip from firmware that receives POCSAG with it (SP9TKN's for the UV-K5): it takes its clock only when it is turned on, its
packet length is lost then, it needs its receive gain, it finds 32 bits in a row and hands over the ones after them, eight words deep, a flag every
four. It is a model: what the real chip does with a page is for a radio to say.   python tests/pager_host.py [pager-decoder.cpp of another version]"""
import ctypes, os, subprocess, sys
import numpy as np
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
APPS = os.environ.get('UV5R_APPS') or os.path.join(os.path.dirname(ROOT), 'UV-5R-Mini-Apps')
SRC = sys.argv[1] if len(sys.argv) > 1 else os.path.join(APPS, 'pager-decoder', 'pager-decoder.cpp')
OUT = os.path.join(ROOT, 'build', 'host_pager')
os.makedirs(OUT, exist_ok=True)
if not os.path.exists(SRC):
    print('pager_host: skipped (no apps checkout)')
    sys.exit(0)
if os.name == 'nt' and os.path.isdir('C:/msys64/mingw64/bin'):
    os.add_dll_directory('C:/msys64/mingw64/bin')

STUB = r'''
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#ifdef _WIN32
#define EXPORT extern "C" __declspec(dllexport)
#else
#define EXPORT extern "C"
#endif
#include "%s"
extern "C" {
bool (*gMonApp)(const char *s);
uint32_t gAppMode, gAppsUptimeMs, gAppModeIdx;
__typeof__(gVfo) gVfo;
__typeof__(APP_Vfo()) APP_Vfo(void) { return &gVfo; }
}
static uint16_t rg[128], fifo[8], flags;
static uint8_t air[400000];                              /* bits on the air, one to a byte; 2: noise */
static uint32_t nair, abaud, a0;                         /* from ms a0 on */
static uint32_t T, nf, words, plen, clk, sr32, nsr, cur, nbits, saves, says;
static double tnext;
static uint32_t empty, full;
#ifdef OLD                                               /* a version before 0.6 */
#define busy() false
#else
#define busy() (s_pager && s_pager->chip.state)
#endif
static bool insync, on;
static double skew = 1;
static int32_t quirk_len, quirk_lsb;                   /* packets of 256 bytes at most; the first bit of a byte is its lowest */
static void (*bg)(bool);
static char said[64];
static uint8_t flash[0x100000], kept, kept_have;
static uint32_t lfsr = 0x1234567;
static uint32_t rnd(void) { lfsr ^= lfsr << 13; lfsr ^= lfsr >> 17; lfsr ^= lfsr << 5; return lfsr; }
static uint32_t want(void)
{
	uint32_t w = (uint32_t)rg[0x5A] << 16 | rg[0x5B], r = 0;
	if (!quirk_lsb) return w;
	for (unsigned i = 0; i < 32; i++) r |= (w >> i & 1u) << (i ^ 7u);
	return r;
}
static void bit(unsigned b)
{
	if (!insync) {
		sr32 = sr32 << 1 | b;
		if (nsr < 32) nsr++;
		if (nsr >= 32 && (rg[0x59] & 8) && sr32 == want()) { insync = true; flags |= 2; cur = nbits = words = 0; }
		return;
	}
	/* a byte's first bit is its highest; the first byte of a word is the low one */
	unsigned at = nbits & 15u;
	if (b) cur |= 1u << (quirk_lsb ? at : at < 8 ? 7 - at : 23 - at);
	if ((++nbits & 15u) == 0) {
		if (nf < 8) fifo[nf++] = (uint16_t)cur; else if (busy()) full++;
		cur = 0;
		words++;
		if (nf == (rg[0x5E] & 7u)) flags |= 1u << 12;
		if (words * 2u >= plen) { flags |= 1u << 13; insync = false; nsr = 0; rg[0x59] &= ~0x1000u; }
	}
}
static uint32_t us;                                      /* each look at the clock takes some time too */
static void ms1(void)
{
	T++;
	gAppsUptimeMs++;
	bool rx = on && (rg[0x59] & 0x1000) && (rg[0x3F] & 0x3002);
	bool gain = (rg[0x58] >> 8 & 3u) == 3u && (rg[0x48] >> 4 & 63u) && rg[0x43] == 0x4048 && (rg[0x70] & 0x80);
	double my = clk / 10.32444, now = T / 1000.;
	if (!rx || my < 100) { tnext = now; return; }
	if (tnext < now - .002) tnext = now;
	bool same = nair && my > abaud * .99 && my < abaud * 1.01;
	while (tnext < now) {
		double p = (tnext - a0 / 1000.) * abaud * skew;
		int64_t i = p < 0 ? -1 : (int64_t)p;
		bool heard = i >= 0 && i < (int64_t)nair && gain && air[i] < 2;
		tnext += 1. / my;
		if (same && i >= 0 && i < (int64_t)nair)         /* its clock follows the bits */
			tnext = a0 / 1000. + (i + 1.5) / (abaud * skew);
		bit((heard ? air[i] : rnd() & 1u) ^ (rg[0x59] >> 10 & 1u));
	}
}
extern "C" {
void MON_Line(const char *s) { (void)s; }
RadioState_t RADIO_State(void) { return RADIO_RX; }
void RADIO_ProbeBegin(void) {} void RADIO_ProbeEnd(void) {} void RADIO_Apply(void) { rg[0x3F] = 0; }
void RADIO_ProbeListen(uint32_t f) { rg[0x47] = f ? 0x6140 : 0x6040; }
void RADIO_Beep(uint16_t a, uint16_t b) { (void)a; (void)b; }
uint16_t BK4819_ReadRegister(uint8_t r)
{
	if (r == 0x5F) { uint16_t w = fifo[0]; if (!nf) empty++; if (nf) { nf--; for (unsigned i = 0; i < 7; i++) fifo[i] = fifo[i + 1]; } return w; }
	return r == 0x67 ? 160 : rg[r & 127];
}
void BK4819_WriteRegister(uint8_t r, uint16_t v)
{
	if (r == 0x58) {
		bool was = on;
		on = v & 1u;
		if (on && !was) { clk = rg[0x72]; plen = 0; tnext = T / 1000.; }
	}
	if (r == 0x5D && (rg[0x58] & 1u)) plen = ((v >> 8) | (quirk_len ? 0u : (v & 0xE0u) << 3)) + 1u;
	rg[r & 127] = v;
	if (r == 0x59 && (v & 0x4000)) { nf = 0; insync = false; nsr = 0; }
	if (r == 0x59 && !(v & 0x1000)) insync = false;
}
uint16_t BK4819_TakeFlags(uint16_t m) { uint16_t f = flags & m; flags &= ~m; return f; }
uint32_t SYSTEM_Raw(void) { us += 20; if (us >= 1000) { us -= 1000; ms1(); } return T * 375u; }
uint32_t SYSTEM_TicksPerSec(void) { return 375000u; }
bool WIRE_Start(WireTap_t t) { (void)t; return false; } void WIRE_Stop(void) {} bool WIRE_On(void) { return false; }
void APP_HoldSaves(bool on_) { (void)on_; } void APP_OwnSide(void) {} void APP_Step(int d) { gVfo.freq += d * 1250; }
void APP_ModeSay(const char *t, uint16_t c) { (void)c; strncpy(said, t, 63); says++; }
bool APP_Background(void (*t)(bool)) { bg = t; return true; }
void ST7735S_FillRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint16_t c) { (void)x; (void)y; (void)w; (void)h; (void)c; }
void UI_TitleBar(const char *a, const char *b) { (void)a; (void)b; }
uint8_t UI_PrintPadded(const char *t, uint8_t x, uint8_t y, uint16_t c, uint16_t b, uint8_t n) { (void)t; (void)y; (void)x; (void)c; (void)b; (void)n; return 0; }
char *APPS_PutInt(char *o, int v) { return o + sprintf(o, "%%d", v); }
void EXTFLASH_Read(uint32_t a, uint8_t *b, uint32_t n) { for (; n--; a++) *b++ = a >= 0x100000u && a < 0x200000u ? flash[a - 0x100000u] : 0xFF; }
static uint32_t st_load(uint32_t, void *b, uint32_t) { if (!kept_have || gAppMode) return 0; *(uint8_t *)b = kept; return 1; }
static uint32_t st_save(uint32_t, const void *b, uint32_t) { kept = *(const uint8_t *)b; kept_have = 1; saves++; return 1; }
const void *SYS_Feature(uint16_t id, uint16_t) { static const StorageFeature_t st = { sizeof st, 1, st_load, st_save, 0 }; return id == SYS_FEATURE_STORE ? &st : 0; }
}
EXPORT void sim_new(double sk, int shortpk) { memset(rg, 0, sizeof rg); rg[0x48] = 0xB3BF; rg[0x2B] = 0; nair = 0; T = 0; on = insync = false; flags = 0; nf = 0; skew = sk; quirk_len = shortpk & 1; quirk_lsb = shortpk >> 1; said[0] = 0; says = 0; }
EXPORT void sim_air(const uint8_t *b, uint32_t n, uint32_t baud) { memcpy(air, b, n); nair = n; abaud = baud; a0 = T + 100; }
EXPORT void sim_open(int rate) { gVfo.freq = 43998750; enter(); tick(true); key(KEY_ACT_MENU); while (rate-- > 0) key(KEY_7); }
EXPORT void sim_mode(void) { gVfo.freq = 43998750; gAppMode = 1; enter(); leave(); gAppMode = 0; }
EXPORT void sim_run(uint32_t ms, uint32_t turn) { for (uint32_t e = T + ms; T < e;) { if (bg) bg(true); else tick(false); for (uint32_t i = 0; i < turn; i++) ms1(); } }
EXPORT void sim_end(void) { if (bg) { bg(false); bg = 0; } else { key(KEY_ACT_EXIT); leave(); } }
EXPORT int sim_pages(void) { return s_pager ? (int)s_pager->pages() : -1; }
EXPORT const char *sim_text(int i) { return s_pager->page[i].text; }
EXPORT uint32_t sim_cap(int i) { return s_pager->page[i].cap; }
EXPORT int sim_kind(int i) { return s_pager->page[i].kind * 10 + s_pager->page[i].func; }
EXPORT const char *sim_said(void) { return said; }
EXPORT uint32_t sim_says(void) { return says; }
EXPORT uint32_t sim_reg(uint32_t r) { return rg[r & 127]; }
EXPORT uint8_t *sim_flash(void) { return flash; }
EXPORT void sim_keep(int have, int v) { kept_have = (uint8_t)have; kept = (uint8_t)v; }
EXPORT uint32_t sim_fifo(int i) { uint32_t v = i ? full : empty; if (i) full = 0; else empty = 0; return v; }
EXPORT int sim_kept(void) { return kept_have ? kept : -1; }
'''


def build(src, name):
    c, dll = os.path.join(OUT, name + '_stub.cpp'), os.path.join(OUT, name + ('.dll' if os.name == 'nt' else '.so'))
    open(c, 'w', encoding='utf8').write((STUB % '@').replace('"@"', '"%s"' % os.path.abspath(src).replace('\\', '/')))
    subprocess.run(['g++', '-std=gnu++17', '-O2', '-D_Static_assert=static_assert', '-DREMOTE_ENABLE=1', *(['-DOLD'] if len(sys.argv) > 1 else []), '-w', '-fpermissive', '-shared', '-fPIC', '-I', os.path.dirname(src), '-I', os.path.join(ROOT, 'src'), '-o', dll, c],
                   check=True, env=dict(os.environ, PATH=os.environ['PATH'] + os.pathsep + r'C:\msys64\mingw64\bin'))
    L = ctypes.CDLL(dll)
    L.sim_new.argtypes = [ctypes.c_double, ctypes.c_int]
    L.sim_text.restype = L.sim_said.restype = ctypes.c_char_p
    L.sim_flash.restype = ctypes.c_void_p
    return L


# ---- a sender
SYNC, IDLE = 0x7CD215D8, 0x7A89C197


def bch(d):                                              # 21 bits -> the codeword
    r = d << 10
    for i in range(30, 9, -1):
        if r >> i & 1:
            r ^= 0x769 << (i - 10)
    w = (d << 10 | r) << 1
    return w | bin(w).count('1') & 1


def page(cap, func, text=None, numeric=False):           # -> (frame, codewords)
    out = [bch((cap >> 3) << 2 | func)]
    if text is not None:
        if numeric:
            bits = [int(b) for ch in text for b in format('0123456789.U -]['.index(ch), '04b')[::-1]]
            bits += [0, 0, 1, 1] * (-len(bits) % 20 // 4)    # spaces
        else:
            bits = [ord(ch) >> k & 1 for ch in text + '\x04' for k in range(7)]
            bits += [0] * (-len(bits) % 20)
        for i in range(0, len(bits), 20):
            out.append(bch(1 << 20 | int(''.join(map(str, bits[i:i + 20])), 2)))
    return cap & 7, out


def send(pages, pre=576):                                # -> bits, first on the air first
    words = []
    for frame, w in pages:
        while len(words) % 16 != 2 * frame:
            words.append(IDLE)
        words += w
    words.append(IDLE)
    words += [IDLE] * (-len(words) % 16)
    b = [1 - (i & 1) for i in range(pre)]
    for i in range(0, len(words), 16):
        for w in [SYNC] + words[i:i + 16]:
            b += [w >> k & 1 for k in range(31, -1, -1)]
    return np.array(b, np.uint8)


bad = 0


def check(ok, what):
    global bad
    bad += not ok
    print(('ok    ' if ok else 'FAIL  ') + what, flush=True)


BAUD = (512, 1200, 2400)
L = build(SRC, 'pager%d' % (len(sys.argv) > 1))


def hear(bits, ri, turn=10, rate=None, mode=False, skew=1.0, shortpk=0, tail=2500):
    """the pages the app shows, the newest first"""
    L.sim_new(skew, shortpk)
    L.sim_keep(0, 0)
    if mode:
        L.sim_mode()
    else:
        L.sim_open({1: 0, 2: 1, 3: 2, 0: 3}[ri if rate is None else rate])
    L.sim_run(300, turn)
    b = np.ascontiguousarray(bits, np.uint8)
    L.sim_air(b.ctypes.data_as(ctypes.c_void_p), len(b), BAUD[ri])
    L.sim_run(int(len(b) * 1000 / BAUD[ri]) + tail, turn)
    if mode:
        got = [L.sim_said().decode()]
    else:
        got = [(L.sim_cap(i), L.sim_kind(i), L.sim_text(i).decode('latin1')) for i in range(L.sim_pages())]
    L.sim_end()
    return got


A, N, TONE = 0, 10, 20
LONG = 'PUMP 3 AT THE NORTH STATION HAS STOPPED. PLEASE CALL THE CONTROL ROOM ON 555 0142 X'
JOB = [page(1234567, 3, 'Test page, call 555 0100'), page(1000002, 0, '555-0123', True), page(77, 1), page(2000004, 3, LONG)]
WANT = [(2000004, A + 3, LONG), (77, None, ''), (1000002, N, '555-0123'), (1234567, A + 3, 'TEST PAGE, CALL 555 0100')]


def right(got, want=WANT):
    return len(got) == len(want) and all(g[0] == w[0] and (w[1] is None or g[1] == w[1]) and g[2] == w[2] for g, w in zip(got, want))


if len(sys.argv) > 1:                                    # another version: only what it reads
    for ri in range(3):
        print(BAUD[ri], hear(send(JOB), ri))
    sys.exit(0)

inv = lambda b: b ^ 1
b0 = send(JOB)
for ri in range(3):
    got = hear(b0, ri)
    check(right(got), '%d bits/s: four pages (letters, figures, no text, 83 letters): %s' % (BAUD[ri], got if not right(got) else 'all right'))
    for what, b, q in (('upside down', inv(b0), 0), ('a chip that gives the bits of a byte the other way round', b0, 2), ('both', inv(b0), 2)):
        check(right(hear(b, ri, shortpk=q)), '%d bits/s, %s' % (BAUD[ri], what))
    L.sim_fifo(1)
    slow = [(t, right(hear(b0, ri, turn=t)), L.sim_fifo(1)) for t in ((25, 60), (25, 40, 50, 60), (15, 20, 25, 30))[ri]]
    print('     ', slow)
    check(all(s[1] for s in slow), '%d bits/s, a slow main loop (25 and %d ms a turn)' % (BAUD[ri], (60, 60, 30)[ri]))
    check(right(hear(b0, ri, skew=1.00004)) and right(hear(b0, ri, skew=.99996)), '%d bits/s, the sender 40 millionths fast and slow' % BAUD[ri])
    many = [page(100000 + 8 * k, 3, 'MESSAGE NUMBER %d OF A LONG TRANSMISSION' % k) for k in range(8)]
    got = hear(send(many), ri)
    check(len(got) == 8 and all(g[2] == 'MESSAGE NUMBER %d OF A LONG TRANSMISSION' % (7 - i) for i, g in enumerate(got)), '%d bits/s: eight pages in a row, %d right' % (BAUD[ri], sum('TRANSMISSION' in g[2] for g in got)))
    got = hear(send(many), ri, shortpk=1)
    check(len(got) >= 6, '%d bits/s, a chip that knows packets of 256 bytes only: %d of 8 pages at least begun' % (BAUD[ri], len(got)))
    got = hear(b0, ri, rate=3)
    check(right(got), '%d bits/s with the rate at ALL' % BAUD[ri])

rng = np.random.default_rng(1)
one = [page(1234567, 3, 'PLEASE CALL THE CONTROL ROOM NOW')]
text = 'PLEASE CALL THE CONTROL ROOM NOW'
for ber, least, clean in ((.01, 38, 36), (.03, 30, 10)):       # at 3 % one word in 14 has more wrong bits than the code can put right: 13 words whole four times in ten
    ok = part = wrong = 0
    for k in range(40):
        b = send(one)
        b = b ^ (rng.random(len(b)) < ber)
        got = hear(b, 1)
        t = [g[2] for g in got if g[0] == 1234567]
        ok += t == [text]
        part += bool(t) and len(t[0]) == len(text) and all(x == y or x == '?' for x, y in zip(t[0], text))
        wrong += any(g[0] != 1234567 for g in got)
    check(part >= least and ok >= clean and wrong <= 2, '%.0f %% of the bits wrong, 40 pages: %d whole, %d right but for letters shown as ?, %d calls with a wrong number' % (100 * ber, ok, part, wrong))
b = send(one)
x = b.copy(); x[576 + 32 + 32 * 15 + 32 + 40:576 + 32 + 32 * 15 + 32 + 90] ^= 1
for what, x in (('a bit too many in the middle of the batch', np.insert(b, 576 + 32 + 32 * 9 + 5, 1)), ('a bit missing there', np.delete(b, 576 + 32 + 32 * 9 + 5))):
    got = hear(np.append(x, 0) if len(x) % 2 else x, 1)
    check(len(got) == 1 and got[0][0] == 1234567 and got[0][2].count('?') <= 6, '%s: %s' % (what, got))
two = send([page(8, 3, LONG)])
x = two.copy(); x[576 + 544:576 + 576] = rng.integers(0, 2, 32)
got = hear(x, 1)
check(len(got) == 1 and got[0][2] == LONG, 'the second batch\'s sync word lost in a fade: the page goes on')
x = two.copy(); x[576 + 32 + 32 * 6:576 + 32 + 32 * 8] = 2
got = hear(x, 1)
check(len(got) == 1 and got[0][2][:10] == LONG[:10] and got[0][2][-40:] == LONG[-40:] and '?' in got[0][2], 'two words lost: only their letters: %s' % got)
hour = hear(np.full(1200 * 300, 2, np.uint8), 1, turn=20)
check(not hour, 'five minutes of noise: %d pages' % len(hour))
voice = np.tile([1, 1, 0, 0, 1, 0, 1, 0], 9000).astype(np.uint8)
check(not hear(voice, 1), 'a pattern that is no page: none')
x = np.concatenate([np.tile([1, 0], 4000).astype(np.uint8), send(one)])
check([g[2] for g in hear(x, 1)] == [text], 'a page after a long tone like a preamble')

# as the main screen's mode; the rate kept by the app, on a system that opens the app's bytes for a mode and on one that does not
got = hear(send(one), 1, mode=True)
check(got == ['POC 1234567 PLEASE C'], 'as a mode: the main screen says %r' % got[0])
F = L.sim_flash()
def shelf(v):
    ctypes.memset(F, 0xFF, 0x100000)
    head = b'XAP1' + bytes(8) + bytes([30, 0, 6, 0]) + bytes(8) + b'PAGER'.ljust(16, b'\0')
    ctypes.memmove(F + 3 * 4096, head, len(head))
    rec = b'ADA1' + (4).to_bytes(4, 'little') + (0x31524750).to_bytes(4, 'little') + bytes(4) + b'\1\0\0\0' + bytes([v])
    ctypes.memmove(F + 8 * 4096, rec, len(rec))
for v in (0, 2, 3):
    shelf(v)
    got = hear(send(one), 0 if v != 2 else 2, mode=True)
    check(got == ['POC 1234567 PLEASE C'], 'as a mode, the rate kept at %s' % ('512', '', '2400', 'ALL')[v])
shelf(9)
check(hear(send(one), 1, mode=True) == ['POC 1234567 PLEASE C'], 'a kept rate that is none: 1200')
L.sim_new(1.0, 0); L.sim_keep(0, 0); L.sim_open(2); L.sim_run(50, 10); L.sim_end()
check(L.sim_kept() == 3 and L.sim_reg(0x48) == 0xB3BF and not L.sim_reg(0x58) and not L.sim_reg(0x3F), 'left: the rate kept, the modem off, the radio\'s level back')
e, f = L.sim_fifo(0), L.sim_fifo(1)
check(not e and not f, 'the FIFO read while empty %d times, words lost because it was full %d' % (e, f))
print('pager_host: %s' % ('%d failed' % bad if bad else 'all passed'))
sys.exit(bad > 0)
