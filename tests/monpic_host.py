#!/usr/bin/env python3
"""The remote control's picture: src/app/monpic.c's lines read by web/lib/remote.js must give the same pixels."""
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'build', 'monpic_host.exe')
os.makedirs(os.path.dirname(OUT), exist_ok=True)
subprocess.check_call(['gcc', '-std=c11', '-Wall', '-Wextra', '-I' + os.path.join(ROOT, 'src'),
                       os.path.join(ROOT, 'tests', 'monpic_host.c'), os.path.join(ROOT, 'src', 'app', 'monpic.c'),
                       '-o', OUT])
lines = subprocess.check_output([OUT])
sys.exit(subprocess.run(['node', os.path.join(ROOT, 'tests', 'monpic_host.mjs')], input=lines).returncode)
