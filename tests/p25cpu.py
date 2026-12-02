"""The P25 CPU test's PC side (tests/p25cpu_app.c on the radio, built by tests/p25cpu_make.py). Needs the P25 receiver's
source (UV-5R-Mini-Apps/p25fm) and a host gcc.
  prep REC.sdriq MHZ [SECONDS]  (an SDRangel recording)   FM-demodulate around MHZ (the carrier is looked for within 50 kHz), the receiver's first stage
                                 (as C4FM_Feed), checks on the PC, saves build/tmp/p25cpu.npy
  send                           sends the samples to P25 CPU on the radio (RADIO=...) in blocks, decodes each, prints the totals"""
import ctypes, os, subprocess, sys, time
import numpy as np
from scipy import signal
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'build', 'tmp', 'p25cpu.npy')
FS = 600000


def host():
    apps = os.path.join(os.environ.get('UV5R_APPS') or os.path.join(os.path.dirname(ROOT), 'UV-5R-Mini-Apps'), 'p25fm')
    c = os.path.join(ROOT, 'build', 'tmp', 'c4fm24.c')
    open(c, 'w').write('#include "c4fm.c"\n'
                       'void C4FM_Tsbk(const uint8_t *m) { (void)m; }\nvoid C4FM_Voice(const uint8_t *m) { (void)m; }\n'
                       'void C4FM_Lc(const uint8_t *m) { (void)m; }\nvoid C4FM_Es(const uint8_t *m) { (void)m; }\n'
                       'void feed24(const int16_t *v, uint32_t n) { for (uint32_t i = 0; i < n; i++) s->ring[s->in++ & (RING - 1u)] = v[i]; }\n')
    dll = os.path.join(ROOT, 'build', 'tmp', 'c4fm24.dll')
    env = dict(os.environ, PATH=os.environ['PATH'] + os.pathsep + r'C:\msys64\mingw64\bin')
    subprocess.run(['gcc', '-std=c11', '-O2', '-shared', '-I', apps, '-o', dll, c], check=True, env=env)
    return ctypes.CDLL(dll)


class St(ctypes.Structure):
    _fields_ = [(n, ctypes.c_uint32) for n in ('syncs', 'nids', 'nid_bad', 'tsbk_ok', 'tsbk_bad', 'ldus', 'lost')] + \
               [('nac', ctypes.c_uint16), ('duid', ctypes.c_uint8), ('dev', ctypes.c_float), ('off', ctypes.c_float), ('eye', ctypes.c_float)]


def first_stage(x):
    """C4FM_Feed's two moving sums, one of 25 kept, >> 7, as int16 (uint32 arithmetic)"""
    x = np.asarray(np.round(x), dtype=np.int64)
    i1 = np.cumsum(x) & 0xFFFFFFFF
    i2 = np.cumsum(i1) & 0xFFFFFFFF
    k = i2[24::25]
    d = np.diff(np.concatenate([[0], k])) & 0xFFFFFFFF
    e = np.diff(np.concatenate([[0], d])) & 0xFFFFFFFF
    e = e.astype(np.uint32).view(np.int32) >> 7
    return np.clip(e, -32767, 32767).astype(np.int16)


def prep(rec, mhz, secs):
    fs, fc = np.frombuffer(open(rec, 'rb').read(12), dtype='<u4,<u8')[0]
    raw = np.fromfile(rec, dtype=np.int32, offset=32, count=int(secs * fs) * 2).astype(np.float32)
    x = raw[0::2] + 1j * raw[1::2]
    f, p = signal.welch(x[:fs], fs, nperseg=8192, return_onesided=False)
    want = mhz * 1e6 - fc
    m = np.abs(f - want) < 50000
    car = f[m][np.argmax(p[m])]
    print('carrier at %.4f MHz (asked %.4f)' % ((fc + car) / 1e6, mhz))
    x *= np.exp(-2j * np.pi * (car / fs * np.arange(len(x)) % 1)).astype(np.complex64)
    x = signal.resample_poly(x, FS // 1000, fs // 1000).astype(np.complex64)
    L = host()
    S = St.in_dll(L, 'gC4fm')
    room = (ctypes.c_uint64 * 800)()
    best = None
    for wide in (9000, 12500):
        z = signal.oaconvolve(x, signal.firwin(801, wide / 2, fs=FS).astype(np.float32), 'same')
        dem = np.angle(z[1:] * np.conj(z[:-1])) * FS / 2 / np.pi * 50000 / 75000
        s24 = first_stage(dem)
        for way in ('feed', 'feed24'):
            L.C4FM_Reset(room)
            if way == 'feed':
                a = np.asarray(np.round(dem), dtype=np.int32)
                for k in range(0, len(a) - 499, 500):
                    b = a[k:k + 500].copy()
                    L.C4FM_Feed(b.ctypes.data_as(ctypes.c_void_p), 500)
                    L.C4FM_Poll()
            else:
                for k in range(0, len(s24), 256):
                    b = s24[k:k + 256].copy()
                    L.feed24(b.ctypes.data_as(ctypes.c_void_p), len(b))
                    L.C4FM_Poll()
            print('%5d Hz %-6s: syncs %d nids %d bad %d nac %03X tsbk %d bad %d' % (wide, way, S.syncs, S.nids, S.nid_bad, S.nac, S.tsbk_ok, S.tsbk_bad))
            if way == 'feed24' and (best is None or S.tsbk_ok > best[0]):
                best = (S.tsbk_ok, s24)
    np.save(OUT, best[1])
    print('saved %d samples (%.1f s), %d messages expected' % (len(best[1]), len(best[1]) / 24000, best[0]))


def send():
    sys.path.insert(0, os.path.join(ROOT, 'tools'))
    import radiomon
    s24 = np.load(OUT)
    p = subprocess.Popen([sys.executable, os.path.join(ROOT, 'tools', 'radiomon.py'), 'serve', '--port', os.environ.get('RADIO', 'COM4')],
                         stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, cwd=ROOT)
    try:
        for _ in range(25):
            time.sleep(1)
            try:
                if 'pong' in radiomon.send('ping', 3): break
            except OSError:
                pass
        r = radiomon.send('app i', 5).strip()
        print(r)
        cap = int(r.split('buf ')[1].split()[0])
        if cap < 1024: sys.exit('no buffer')
        print(radiomon.send('app c', 15).strip())
        print(radiomon.send('app z', 5).strip())
        per = 45
        block = cap // per * per
        t0 = time.time()
        for b0 in range(0, len(s24), block):
            blk = s24[b0:b0 + block]
            for i in range(0, len(blk), per):
                h = blk[i:i + per].astype('<i2').tobytes().hex().upper()
                for _ in range(3):
                    r = radiomon.send('app d ' + h, 5)
                    if '@d' in r: break
                else:
                    sys.exit('no answer: ' + r)
            r = radiomon.send('app r', 15).strip()
            print('%.1f s sent, %.0f s so far: %s' % ((b0 + len(blk)) / 24000, time.time() - t0, r.splitlines()[0]), flush=True)
    finally:
        p.kill(); p.wait()


if __name__ == '__main__':
    if sys.argv[1] == 'prep':
        prep(sys.argv[2], float(sys.argv[3]), float(sys.argv[4]) if len(sys.argv) > 4 else 6)
    else:
        send()
