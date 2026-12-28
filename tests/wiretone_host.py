#!/usr/bin/env python3
"""The WIRE TEST app (tests/wiretone_app.c) on the PC with a made-up radio chip and wire. python tests/wiretone_host.py"""
import os, subprocess
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT)
os.makedirs('build/host', exist_ok=True)
exe = os.path.join(ROOT, 'build', 'host', 'wiretone_host' + ('.exe' if os.name == 'nt' else ''))
subprocess.run(['gcc', '-std=gnu11', '-O1', '-Wall', '-Wextra', '-Werror', '-DMONITOR_ENABLE=1', '-DDEBUGGING=1', '-Isrc', 'tests/wiretone_host.c', '-lm', '-o', exe], check=True)
subprocess.run([exe], check=True)
