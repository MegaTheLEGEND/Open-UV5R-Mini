#!/usr/bin/env python3
r"""Test src/radio/fskrx.c with the real src/radio/ax25.c on the PC (tests/fskrx_host.c): a Bell 202 packet as
BK4819 FIFO words, read 7 per almost-full flag, with the tail drained on RX-done and on the carrier timeout.
    python tests/fskrx_host.py
"""
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def main():
    out = os.path.join(ROOT, 'build', 'host')
    os.makedirs(out, exist_ok=True)
    exe = os.path.join(out, 'fskrx_host' + ('.exe' if os.name == 'nt' else ''))
    src = [os.path.join(ROOT, 'tests', 'fskrx_host.c'),
           os.path.join(ROOT, 'src', 'radio', 'fskrx.c'),
           os.path.join(ROOT, 'src', 'radio', 'ax25.c')]
    subprocess.run(['gcc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-I', os.path.join(ROOT, 'src')] +
                   src + ['-o', exe], check=True)
    return subprocess.run([exe]).returncode


if __name__ == '__main__':
    sys.exit(main())
