#!/usr/bin/env python3
r"""Build and run tests/analog_host.c: the real driver/wire.c with its registers replaced by host words.

    python tests/analog_host.py

Needs a host gcc (MSYS2 mingw64 on Windows: put C:\msys64\mingw64\bin on PATH).
"""
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def main():
    out = os.path.join(ROOT, 'build', 'host')
    os.makedirs(out, exist_ok=True)
    exe = os.path.join(out, 'analog_host.exe' if os.name == 'nt' else 'analog_host')
    env = dict(os.environ, TMPDIR=out, TEMP=out, TMP=out)
    r = subprocess.run(['gcc', '-std=c11', '-O1', '-Wall', '-Wextra', '-Werror', '-DWIRE_HOST_TEST',
                        '-I', os.path.join(ROOT, 'src'),
                        os.path.join(ROOT, 'tests', 'analog_host.c'), '-o', exe],
                       env=env, capture_output=True, text=True)
    if r.returncode != 0:
        print(r.stdout + r.stderr)
        print('FAIL: analog_host.c did not build')
        return 1
    return subprocess.run([exe], env=env).returncode


if __name__ == '__main__':
    sys.exit(main())
