#!/usr/bin/env python3
r"""The page's font packer and the radio's own reader agree: node packs a font into a slot's 2048 bytes
(web/lib/fontpack.js), then src/ui/userfont.c (the real validator, in tests/userfont_host.c with its fake external
flash) accepts those bytes and draws a glyph the way the page predicts.

    python tests/fontpack_c_host.py

Needs node and a host gcc (MSYS2 mingw64 on Windows: put C:\msys64\mingw64\bin on PATH).
"""
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)

import userfont_host                      # the same executable, built the same way


def main():
    out = os.path.join(ROOT, 'build', 'host')
    os.makedirs(out, exist_ok=True)
    exe = userfont_host.build()
    if not exe:
        print('FAIL: userfont_host.c did not build')
        return 1

    def ok(cond, what):
        print('%s %s' % ('ok  ' if cond else 'FAIL', what))
        return 0 if cond else 1

    rc = 0
    r = subprocess.run(['node', os.path.join(HERE, 'fontpack_host.mjs'), '--write', out],
                       capture_output=True, text=True, cwd=ROOT)
    if r.returncode != 0:
        print(r.stdout + r.stderr)
        return ok(False, 'tests/fontpack_host.mjs packs the font')
    path = os.path.join(out, 'tiny-font.bin')
    with open(os.path.join(out, 'tiny-font.json'), encoding='utf-8') as f:
        want = json.load(f)
    with open(path, 'rb') as f:
        image = f.read()
    rc |= ok(len(image) == 2048, 'node wrote a slot of 2048 bytes')

    # the radio's validator takes those bytes, and 'A' is the same pixels
    r = subprocess.run([exe, '1', path], capture_output=True, text=True)
    lines = [l for l in r.stdout.replace('\r\n', '\n').split('\n') if l]
    rc |= ok(r.returncode == 0, 'userfont_host: the slot image runs (%s)' % (r.stderr.strip() or 'no error'))
    rc |= ok(lines and lines[0] == 'name=%s width=%d height=%d' % (want['name'], want['width'], want['height']),
             'src/ui/userfont.c accepts the header the page packs: %s' % (lines[0] if lines else '(nothing)'))
    got = lines[1:]
    rc |= ok(got == want['rows'], "and draws 'A' as the page says: %s (the page: %s)" % (got, want['rows']))

    # one byte of the CRC wrong: no font, as the radio says
    broken = bytearray(image)
    broken[30] ^= 1
    bad = os.path.join(out, 'tiny-font-broken.bin')
    with open(bad, 'wb') as f:
        f.write(broken)
    r = subprocess.run([exe, '2', bad], capture_output=True, text=True)
    lines = [l for l in r.stdout.replace('\r\n', '\n').split('\n') if l]
    rc |= ok(lines[:1] == ['empty'], 'a wrong CRC: the radio says the slot is empty')

    if rc:
        print('FAIL')
    return 1 if rc else 0


if __name__ == '__main__':
    sys.exit(main())
