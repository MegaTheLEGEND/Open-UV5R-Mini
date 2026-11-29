#!/usr/bin/env python3
r"""Test src/radio/txt.c and txtaes.c on the PC (tests/txt_host.c): the text packets, AES-CMAC against RFC 4493's vectors, the
encrypted packets, changed packets refused.
Needs a host gcc (MSYS2 mingw64 on Windows: C:\msys64\mingw64\bin first on PATH).

    python tests/txt_host.py
"""
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def main():
    out = os.path.join(ROOT, 'build', 'host')
    os.makedirs(out, exist_ok=True)
    exe = os.path.join(out, 'txt_host' + ('.exe' if os.name == 'nt' else ''))
    subprocess.run(['gcc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-I', os.path.join(ROOT, 'src'),
                    os.path.join(ROOT, 'tests', 'txt_host.c'), os.path.join(ROOT, 'src', 'radio', 'txt.c'),
                    os.path.join(ROOT, 'src', 'radio', 'txtaes.c'), '-o', exe], check=True)
    r = subprocess.run([exe], capture_output=True, text=True)
    print(r.stdout.rstrip())
    return r.returncode


if __name__ == '__main__':
    sys.exit(main())
