#!/usr/bin/env python3
"""A sector that does not reach the flash in a programming session (src/app/program.c): the PC is refused from then
on, and the screen says so.

    python tests/program_fail_host.py

Needs a host gcc; no CHIRP checkout.
"""
import ctypes
import sys
import threading
import time

from chirp_host import FLASH, Pipe, build


def crypt(data):
    return bytes(x if k == 32 or x in (0, 255, k, k ^ 255) else x ^ k for i, x in enumerate(data) for k in [b'CO 7'[i % 4]])


def main():
    lib = build('cable')
    lib.test_flash.restype = ctypes.POINTER(ctypes.c_uint8 * FLASH)
    lib.test_screen.restype = ctypes.c_char_p
    flash = lib.test_flash().contents
    ctypes.memset(flash, 255, FLASH)
    assert lib.test_seed() == 0 and lib.test_load()
    stop = threading.Event()

    def loop():
        while not stop.is_set():
            lib.test_poll()
            time.sleep(.001)

    t = threading.Thread(target=loop, daemon=True)
    t.start()
    p = Pipe(lib, False)

    def write(a, data):
        p.write(bytes([87, a >> 8, a & 255, len(data)]) + crypt(data))
        return p.read(1)

    try:
        p.write(b'PROGRAMCOLORPROU')
        assert p.read(1) == b'\x06'
        lib.test_fail_erase(1)
        assert write(0xA000, bytes(64)) == b'\x06'   # only in RAM so far
        time.sleep(1.0)                              # quiet: written now, and it fails
        assert write(0xA040, bytes(64)) == b'\x15', 'the next block is refused'
        p.write(b'E')
        time.sleep(.5)
        assert lib.test_screen() == b'WRITE FAIL', lib.test_screen()
    finally:
        lib.test_fail_erase(0)
        p.write(b'E')
        stop.set()
        t.join(8)
    print('program_fail_host: all passed')
    return 0


if __name__ == '__main__':
    sys.exit(main())
