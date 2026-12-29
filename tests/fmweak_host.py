#!/usr/bin/env python3
"""PC test of the weak FM station code (src/radio/fmweak.c). python tests/fmweak_host.py"""
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'build', 'fmweak_host')
os.makedirs(OUT, exist_ok=True)
exe = os.path.join(OUT, 'fmweak_host.exe')
subprocess.run(['gcc', '-std=gnu11', '-O2', '-Wall', '-Wextra', '-Werror', '-fsanitize=undefined', '-fsanitize-trap=undefined', '-I', os.path.join(ROOT, 'src'),
                os.path.join(ROOT, 'tests', 'fmweak_host.c'), os.path.join(ROOT, 'src', 'radio', 'fmweak.c'), '-lm', '-o', exe], check=True)
sys.exit(subprocess.run([exe]).returncode)
