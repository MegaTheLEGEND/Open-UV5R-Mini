#!/usr/bin/env python3
"""P25E's ciphers and error correction (UV-5R-Mini-Apps/p25e, or UV5R_APPS) on the PC: the key streams against OpenSSL's (the Python package
cryptography), the message indicator's register, the Reed-Solomon codes against published words of their tables and with errors put in.
    python tests/p25e_host.py"""
import ctypes, os, random, subprocess, sys, warnings
warnings.simplefilter('ignore')
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
APPS = os.environ.get('UV5R_APPS') or os.path.join(os.path.dirname(ROOT), 'UV-5R-Mini-Apps')
A = os.path.join(APPS, 'p25e')
if not os.path.isdir(A):
    print('p25e_host: skipped, no p25e in ' + APPS)
    sys.exit(0)
try:
    from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
except ImportError:
    print('p25e_host: skipped, needs the Python package cryptography')
    sys.exit(0)
try:
    from cryptography.hazmat.decrepit.ciphers.algorithms import ARC4, TripleDES
except ImportError:
    ARC4, TripleDES = algorithms.ARC4, algorithms.TripleDES
OUT = os.path.join(ROOT, 'build', 'host')
os.makedirs(OUT, exist_ok=True)
dll = os.path.join(OUT, 'p25e_ciph.dll' if os.name == 'nt' else 'p25e_ciph.so')
subprocess.run(['gcc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-shared', '-fPIC', '-I', A, '-o', dll, os.path.join(A, 'cipher.c'), os.path.join(A, 'rs64.c')], check=True)
if os.name == 'nt' and os.path.isdir('C:/msys64/mingw64/bin'):
    os.add_dll_directory('C:/msys64/mingw64/bin')
L = ctypes.CDLL(dll)
L.CIPH_Stream.restype = ctypes.c_bool
L.CIPH_Name.restype = ctypes.c_char_p
bad = 0


def check(ok, what):
    global bad
    bad += not ok
    print(('ok    ' if ok else 'FAIL  ') + what, flush=True)


def lfsr(mi, steps=64):                                      # the register as it is described: a new bit at the bottom
    v = int.from_bytes(mi[:8], 'big')
    for _ in range(steps):
        v = (v << 1 | (v >> 63 ^ v >> 61 ^ v >> 45 ^ v >> 37 ^ v >> 26 ^ v >> 14) & 1) & (1 << 64) - 1
    return v.to_bytes(8, 'big') + b'\0'


def rc4(key, n):                                            # OpenSSL takes no key of 13 bytes: this one is checked against it with 16
    s, j, i, out = list(range(256)), 0, 0, bytearray()
    for k in range(256):
        j = (j + s[k] + key[k % len(key)]) & 255
        s[k], s[j] = s[j], s[k]
    j = 0
    for _ in range(n):
        i = (i + 1) & 255
        j = (j + s[i]) & 255
        s[i], s[j] = s[j], s[i]
        out.append(s[(s[i] + s[j]) & 255])
    return bytes(out)


def stream(alg, key, mi, n=213):                             # OpenSSL's
    if alg == 0xAA:
        return rc4(key + mi[:8], 256 + n)[256:]
    if alg in (0x84, 0x89):
        return Cipher(algorithms.AES(key), modes.OFB(mi[:8] + lfsr(mi)[:8])).encryptor().update(bytes(16 + n))[16:]
    return Cipher(TripleDES({8: key * 3, 16: key + key[:8], 24: key}[len(key)]), modes.OFB(mi[:8])).encryptor().update(bytes(8 + n))[8:]


KEYS = {0xAA: 5, 0x81: 8, 0x82: 16, 0x83: 24, 0x84: 32, 0x89: 16}
if __name__ == '__main__':
    r = random.Random(3)
    room = (ctypes.c_uint8 * (384 + 32))(*[0xA5] * 416)
    k = r.randbytes(16)
    check(rc4(k, 600) == Cipher(ARC4(k), None).encryptor().update(bytes(600)), 'this test\'s RC4 is OpenSSL\'s')
    for alg, n in KEYS.items():
        good = 0
        for _ in range(300):
            key, mi, out = r.randbytes(n), r.randbytes(8) + b'\0', (ctypes.c_uint8 * 214)()
            L.CIPH_Stream(alg, key, mi, out, room)
            good += bytes(out) == stream(alg, key, mi) + b'\0'
        L.CIPH_Name.restype = ctypes.c_char_p
        check(good == 300 and L.CIPH_Len(alg) == n, '%s: %d of 300 key streams of 213 bytes the same as OpenSSL\'s' % (L.CIPH_Name(alg).decode(), good))
    check(bytes(room[384:]) == b'\xA5' * 32, 'the room it says is enough')
    out = (ctypes.c_uint8 * 213)()
    check(not L.CIPH_Stream(0x9F, bytes(32), bytes(9), out, room) and not L.CIPH_Len(0), 'a cipher it has not: refused')
    ok = 0
    for _ in range(500):
        mi = r.randbytes(8) + b'\0'
        b = (ctypes.c_uint8 * 9)(*mi)
        L.CIPH_Step(b, False)
        ahead = bytes(b)
        L.CIPH_Step(b, True)
        ok += ahead == lfsr(mi) and bytes(b) == mi
    check(ok == 500, 'the indicator of the next superframe, and back: %d of 500' % ok)
    # the first row of each code's table in TIA-102.BAAA (octal): the word of a one and zeros
    for n, k, row in ((24, 16, '51 45 67 15 64 67 52 12'), (36, 20, '74 37 34 06 02 07 44 64 26 14 26 44 54 13 77 05')):
        w = [1] + [0] * (k - 1) + [int(x, 8) for x in row.split()]
        b = (ctypes.c_uint8 * n)(*w)
        check(L.RS64_Fix(b, n, n - k) == 0 and list(b) == w, 'the (%d,%d) code: the first row of its table is a right word' % (n, k))
        t, fixed, wrong, told = (n - k) // 2, 0, 0, 0
        for _ in range(2000):
            e = r.randint(1, t)
            v = list(w)
            for i in r.sample(range(n), e):
                v[i] ^= r.randint(1, 63)
            b = (ctypes.c_uint8 * n)(*v)
            fixed += L.RS64_Fix(b, n, n - k) == e and list(b) == w
            v = [r.randrange(64) for _ in range(n)]
            told += L.RS64_Fix((ctypes.c_uint8 * n)(*v), n, n - k) >= 0
        check(fixed == 2000 and told < 60, 'up to %d wrong words put right: %d of 2000; noise taken for a word: %d of 2000' % (t, fixed, told))
    print('p25e_host: ' + ('all passed' if not bad else '%d failed' % bad))
    sys.exit(bool(bad))
