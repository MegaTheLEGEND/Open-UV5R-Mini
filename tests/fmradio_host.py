#!/usr/bin/env python3
"""PC test of FM RADIO's presets, keys and screens (src/app/fmradio.c). python tests/fmradio_host.py [folder for the pictures]"""
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, 'src')
OUT = os.path.join(ROOT, 'build', 'fmradio_host')


def run(folder):
    os.makedirs(OUT, exist_ok=True)
    os.makedirs(folder, exist_ok=True)
    exe = os.path.join(OUT, 'fmradio_host.exe')
    ui = [os.path.join(SRC, 'ui', f + '.c') for f in ('status', 'helper', 'font', 'userfont', 'icons', 'screen_apps')]
    subprocess.run(['gcc', '-std=c11', '-O1', '-Wall', '-Wextra', '-Werror', '-Wno-attributes', '-DAPP_FM_ENABLE=1',
                    '-I', os.path.join(ROOT, 'tests', 'stubs'), '-I', SRC, os.path.join(ROOT, 'tests', 'fmradio_host.c')]
                   + ui + ['-o', exe], check=True)
    return subprocess.run([exe, folder]).returncode


if __name__ == '__main__':
    sys.exit(run(sys.argv[1] if len(sys.argv) > 1 else OUT))
