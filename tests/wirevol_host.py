#!/usr/bin/env python3
"""The wire's volume (wirevol.h in the digital voice apps of UV-5R-Mini-Apps): keys 7 and 8 set REG_48 while the app listens, 1 to 9,
5 as it always was; kept when the app is left; the app and its mode start with it; the radio's own level comes back.
python tests/wirevol_host.py"""
import ctypes, os, struct, subprocess, sys
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
APPS = os.environ.get('UV5R_APPS') or os.path.join(os.path.dirname(ROOT), 'UV-5R-Mini-Apps')
OUT = os.path.join(ROOT, 'build', 'host_wirevol')
os.makedirs(OUT, exist_ok=True)
if os.name == 'nt' and os.path.isdir('C:/msys64/mingw64/bin'):
    os.add_dll_directory('C:/msys64/mingw64/bin')
V = open(os.path.join(HERE, 'voice_app_host.py'), encoding='utf8').read()
STUB = V[V.index("STUB = r'''") + 11:]
STUB = STUB[:STUB.index("'''")]
EXTRA = '''
EXPORT void sim_forget(void) { s_wv = s_wv_kept = 5; }                 /* as after a restart: the app's memory new, its kept bytes there */
EXPORT int sim_kept0(void) { return kept[0]; }
EXPORT void sim_keep(uint32_t n, uint32_t v) { kept_n = n; kept[0] = (uint8_t)v; }
EXPORT uint32_t sim_now(void) { return T; }
'''
LEVELS = [0xB230, 0xB290, 0xB2F0, 0xB350, 0xB3B0, 0xB3B3, 0xB3B7, 0xB3BB, 0xB3BF]
VOICE_APPS = {'p25': 'VOICE', 'dmr': 'AVOICE', 'nxdn': 'AVOICE', 'ysf': '', 'dstar': '', 'dpmr': '', 'm17': ''}
SKIP = ('voice.c', 'avoice.c', 'dvoice.c', 'codec2.c')
bad = 0


def check(ok, what):
    global bad
    bad += not ok
    print(('ok    ' if ok else 'FAIL  ') + what, flush=True)


first = None
for app, v in VOICE_APPS.items():
    d = os.path.join(APPS, app)
    if not os.path.isdir(d):
        print('skip  %s: not in the apps checkout' % app)
        continue
    h = open(os.path.join(d, 'wirevol.h'), 'rb').read().replace(b'\r\n', b'\n')
    first = first or h
    check(h == first, '%s: wirevol.h is the same as in the others' % app)
    s = STUB if v else STUB.replace('int %(v)s_Frame', 'void %(v)s_Frame').replace('pass(voice_ms); return 0; }', 'pass(voice_ms); }')
    c, dll = os.path.join(OUT, app + '_stub.c'), os.path.join(OUT, app + ('.dll' if os.name == 'nt' else '.so'))
    open(c, 'w', encoding='utf8').write(s % {'app': app + '.c', 'v': v or 'VOICE', 'n': 8} + EXTRA)
    srcs = [os.path.join(d, f) for f in sorted(os.listdir(d)) if f.endswith('.c') and f != app + '.c' and f not in SKIP and not f.startswith('mbe_')]
    subprocess.run(['gcc', '-std=gnu11', '-O2', '-w', '-shared', '-fPIC', '-I', d, '-I', os.path.join(ROOT, 'src'), '-o', dll, c] + srcs,
                   check=True, env=dict(os.environ, PATH=os.environ['PATH'] + os.pathsep + r'C:\msys64\mingw64\bin'))
    L = ctypes.CDLL(dll)
    var = lambda n: ctypes.c_uint32.in_dll(L, n)
    reg = lambda: L.sim_reg(0x48)
    dn, up, menu = L.sim_key7(), L.sim_key8(), L.sim_menu()

    L.sim_new(4, 9, 0)
    L.sim_setreg(0x48, 0xB3FF)
    L.sim_open(45000000, menu)
    L.sim_run(50)
    check(reg() == 0xB3B0, '%s: starts at 5, 0x%X as before' % (app, reg()))
    got = []
    for _ in range(6):
        L.sim_press(up); got.append(reg())
    for _ in range(10):
        L.sim_press(dn); got.append(reg())
    want = LEVELS[5:] + [LEVELS[8]] * 2 + LEVELS[7::-1] + [LEVELS[0]] * 2
    check(got == want, '%s: 8 up to 9 and 7 down to 1, at once, no further' % app)
    check(var('kept_saves').value == 0, '%s: nothing written while it listens' % app)
    L.sim_press(up)
    L.sim_end()
    check(reg() == 0xB3FF and var('kept_saves').value == 1 and L.sim_kept0() == 2, '%s: left: the radio has its own level back, 2 is kept' % app)
    L.sim_forget()
    L.sim_open(45000000, menu)
    L.sim_run(100)
    check(reg() == LEVELS[1], '%s: opened again after a restart: 2' % app)
    L.sim_end()
    check(var('kept_saves').value == 1, '%s: unchanged: not written again' % app)
    L.sim_forget()
    L.sim_setreg(0x48, 0xB3FF)
    L.sim_mode(45000000)
    a = reg()
    L.sim_setreg(0x48, 0xB3FF)                           # the radio sets its own again (a channel, a menu)
    L.sim_run(L.sim_now() + 600)
    check(a == LEVELS[1] and reg() == LEVELS[1], '%s: as a mode: 2 too, and again after the radio wrote its own' % app)
    L.sim_end()
    # an older system: the mode's own bytes are not open to it (load gives nothing), and it reads them on the shelf
    F = (ctypes.c_uint8 * 0x100000).in_dll(L, 'flash')
    NAME = {'p25': 'P25', 'dmr': 'DMR', 'nxdn': 'NXDN', 'ysf': 'YSF', 'dstar': 'D-STAR', 'dpmr': 'DPMR', 'm17': 'M17'}[app]
    head = lambda name, sectors, magic=b'XAP1': magic + struct.pack('<IIBBBBHHHH', 9000, 0, 30, 0, sectors, 0, 0x108, 3, 3, 209) + name.encode().ljust(16, b'\0') + bytes(4)
    rec = lambda seq, v, key=0x31565757, n=1: b'ADA1' + struct.pack('<IIIHH', seq, key, 0, n, 0) + bytes([v])
    def shelf(parts):
        ctypes.memset(F, 0xFF, len(F))
        for s, b in parts:
            ctypes.memmove(ctypes.addressof(F) + s * 4096, b, len(b))
    app5 = [(1, head('CALC', 5)), (4, rec(9, 9)), (6, head(NAME, 5))]
    for what, parts, lev in (
            ('its record', app5 + [(9, rec(1, 7))], 7), ('the newer of two', app5 + [(9, rec(5, 3)), (10, rec(4, 8))], 3),
            ('the newer in the second', app5 + [(9, rec(5, 3)), (10, rec(6, 8))], 8), ('nothing kept', app5, 5),
            ('a write cut short', app5 + [(9, rec(5, 3)), (10, rec(6, 255))], 3), ('another key', app5 + [(9, rec(5, 3, 1))], 5),
            ('a longer name', [(1, head(NAME + 'X', 5)), (4, rec(1, 2))], 5), ('no sectors of its own', [(1, head(NAME, 2)), (2, rec(1, 2))], 5),
            ('an empty flash', [], 5), ('after a hole', [(250, head(NAME, 6)), (255, rec(1, 1))], 1)):
        L.sim_forget()
        L.sim_keep(0, 0)
        shelf(parts)
        saves = var('kept_saves').value
        L.sim_mode(45000000)
        check(reg() == LEVELS[lev - 1] and var('kept_saves').value == saves, '%s: a mode on an older system, %s: %d' % (app, what, lev))
        L.sim_end()
    shelf([])
    for what, n, val in (('0 kept', 1, 0), ('200 kept', 1, 200), ('nothing kept', 0, 0)):
        L.sim_forget()
        L.sim_keep(n, val)
        L.sim_open(45000000, menu)
        L.sim_run(L.sim_now() + 50)
        check(reg() == LEVELS[4], '%s: %s: 5' % (app, what))
        L.sim_end()
    var('kept_none').value = 1                           # a system without the storage
    L.sim_open(45000000, menu)
    L.sim_press(up)
    L.sim_end()
    check(var('kept_saves').value == 1, '%s: a system without storage: it works, nothing kept' % app)
print('wirevol_host: %s' % ('%d failed' % bad if bad else 'all passed'))
sys.exit(bad > 0)
