#!/usr/bin/env python3
r"""Build and run tests/analog_host.c: the real driver/wire.c with its registers replaced by host words.

    python tests/analog_host.py
    python tests/analog_host.py --sstv path/to/UV-5R-Mini-SSTV/sstv

Needs a host gcc (MSYS2 mingw64 on Windows: put C:\msys64\mingw64\bin on PATH).
"""
import argparse
import os
from pathlib import Path
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--sstv', type=Path, help='optional OK1CDJ app source folder')
    args = parser.parse_args()
    extra = []
    if args.sstv:
        extra = ['-DSSTV_HOST', '-DIO_HOST_TEST', '-I', str(args.sstv),
                 os.path.join(ROOT, 'tests', 'sstv_rx_host.c'), os.path.join(ROOT, 'src', 'app', 'io.c'),
                 str(args.sstv / 'sstv_core.c'), str(args.sstv / 'sstv_link.c'), '-lm']
    out = os.path.join(ROOT, 'build', 'host')
    os.makedirs(out, exist_ok=True)
    exe = os.path.join(out, ('sstv_rx_host' if args.sstv else 'analog_host') + ('.exe' if os.name == 'nt' else ''))
    env = dict(os.environ, TMPDIR=out, TEMP=out, TMP=out)
    r = subprocess.run(['gcc', '-std=c11', '-O1', '-Wall', '-Wextra', '-Werror', '-DWIRE_HOST_TEST',
                        '-DAPP_FM_ENABLE=1', '-I', os.path.join(ROOT, 'src'),
                        os.path.join(ROOT, 'tests', 'analog_host.c'), *extra, '-o', exe, '-lm'],
                       env=env, capture_output=True, text=True)
    if r.returncode != 0:
        print(r.stdout + r.stderr)
        print('FAIL: analog_host.c did not build')
        return 1
    return subprocess.run([exe], env=env).returncode


if __name__ == '__main__':
    sys.exit(main())
