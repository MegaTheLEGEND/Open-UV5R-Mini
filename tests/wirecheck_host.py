#!/usr/bin/env python3
"""The wire check of the apps that read the receive-audio wire (wirecheck.h in UV-5R-Mini-Apps, or UV5R_APPS): every such app has it and all copies
are the same; with a made-up chip and wire it finds the wire, warns without one, and leaves the chip as it was. python tests/wirecheck_host.py"""
import glob, os, re, subprocess, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
APPS = os.environ.get('UV5R_APPS') or os.path.join(os.path.dirname(ROOT), 'UV-5R-Mini-Apps')
files = [f for e in ('c', 'cpp', 'h', 'hpp') for f in glob.glob(os.path.join(APPS, '*', '*.' + e))]
text = {f: open(f, encoding='utf8', errors='replace').read() for f in files if os.path.basename(f) != 'wirecheck.h'}
uses = sorted({os.path.basename(os.path.dirname(f)) for f, s in text.items() if re.search(r'\b(?:WIRE_Start|APP_RxStart|wv_start)\(|analog_stream\(PIN_WIRE', s)})
have = {os.path.basename(os.path.dirname(f)): open(f, 'rb').read().replace(b'\r\n', b'\n') for f in files if os.path.basename(f) == 'wirecheck.h'}
if not have:
    print('wirecheck_host: skipped (no apps checkout with wirecheck.h)')
    sys.exit(0)
miss = [d for d in uses if d not in have]
print('apps that read the wire:', ' '.join(uses))
assert not miss, 'without the check: %s' % miss
assert len(set(have.values())) == 1, 'the copies of wirecheck.h differ'
for d in have:
    n = sum(len(re.findall(r'\bwc_look\(|\bwc_tick\(', s)) for f, s in text.items() if os.path.basename(os.path.dirname(f)) == d)
    assert n, d + ' has the file and does not use it'
os.makedirs(os.path.join(ROOT, 'build', 'host'), exist_ok=True)
exe = os.path.join(ROOT, 'build', 'host', 'wirecheck_host' + ('.exe' if os.name == 'nt' else ''))
subprocess.run(['gcc', '-std=gnu11', '-O1', '-Wall', '-Wextra', '-Werror', '-I', os.path.join(ROOT, 'src'), '-I', os.path.join(APPS, sorted(have)[0]),
                os.path.join(ROOT, 'tests', 'wirecheck_host.c'), '-lm', '-o', exe], check=True)
sys.exit(subprocess.run([exe]).returncode)
