#!/usr/bin/env python3
"""VOX in the main loop (vox_tick in src/app/app.c) with src/radio/vox.c and a stand-in radio: VOX ends only the
transmission it started, and ends it when the main screen is left.

    python tests/vox_host.py

Needs a host gcc (MSYS2 mingw64 on Windows: put C:\\msys64\\mingw64\\bin on PATH).
"""
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def main():
    out = os.path.join(ROOT, 'build', 'host')
    os.makedirs(out, exist_ok=True)
    with open(os.path.join(ROOT, 'src', 'app', 'app.c'), encoding='utf-8') as f:
        app = f.read().replace('\r\n', '\n')
    i = app.index('static void vox_tick(')
    j = app.index('\n}\n', i) + 3
    with open(os.path.join(out, 'vox_tick.h'), 'w', encoding='utf-8') as f:
        f.write(app[i:j])
    if '\tvox_tick(ptt);\n' not in app:
        print('FAIL app.c does not call vox_tick')
        return 1
    exe = os.path.join(out, 'vox_host' + ('.exe' if os.name == 'nt' else ''))
    subprocess.run(['gcc', '-std=c11', '-O1', '-Wall', '-Wextra', '-Werror', '-I', os.path.join(ROOT, 'src'), '-I', out,
                    os.path.join(ROOT, 'tests', 'vox_host.c'), os.path.join(ROOT, 'src', 'radio', 'vox.c'),
                    '-o', exe], check=True)
    return subprocess.run([exe]).returncode


if __name__ == '__main__':
    sys.exit(main())
