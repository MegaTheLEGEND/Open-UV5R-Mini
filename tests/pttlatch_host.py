#!/usr/bin/env python3
"""PTT LATCH (src/app/pttlatch.h) on the PC.

    python tests/pttlatch_host.py

Needs a host gcc (MSYS2 mingw64 on Windows: put C:\\msys64\\mingw64\\bin on PATH).
"""
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
out = os.path.join(ROOT, 'build', 'host')
os.makedirs(out, exist_ok=True)
exe = os.path.join(out, 'pttlatch_host' + ('.exe' if os.name == 'nt' else ''))
subprocess.run(['gcc', '-std=c11', '-O1', '-Wall', '-Wextra', '-Werror', '-I', os.path.join(ROOT, 'src'),
                os.path.join(ROOT, 'tests', 'pttlatch_host.c'), '-o', exe], check=True)
sys.exit(subprocess.run([exe]).returncode)
