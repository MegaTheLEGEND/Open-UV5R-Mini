"""AUDIO LINK on the PC: the radio's encoder (src/app/audiolink.c, built with the host gcc) against the page's decoder
(web/lib/audio.js, in node). Checks the line format, that every line decodes by itself, and the sound's quality.
    python tests/audiolink_host.py"""
import json
import math
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT)
os.makedirs('build', exist_ok=True)
exe = os.path.join('build', 'audiolink_host')
subprocess.run(['gcc', '-std=c11', '-Wall', '-Isrc', '-o', exe, 'tests/audiolink_host.c', 'src/app/audiolink.c', '-lm'],
               check=True)
out = subprocess.run([exe], check=True, capture_output=True, text=True).stdout.split('\n')
kept = [int(l[2:]) for l in out if l.startswith('s ')]
lines = [l[1:] for l in out if l.startswith('%')]

JS = """
import { decodeLine } from './web/lib/audio.js';
let s = '';
process.stdin.on('data', d => s += d).on('end', () => {
  const r = JSON.parse(s).map(l => { const d = decodeLine(l); return d && [d.seq, Array.from(d.samples, v => Math.round(v * 32768))]; });
  process.stdout.write(JSON.stringify(r));
});
"""
dec = json.loads(subprocess.run(['node', '--input-type=module', '-e', JS], input=json.dumps(lines), check=True,
                                capture_output=True, text=True, cwd=ROOT).stdout)
bad = 0


def check(ok, what):
    global bad
    print(('ok    ' if ok else 'FAIL  ') + what)
    bad += not ok


check(len(lines) == len(kept) // 120, f'{len(lines)} lines for {len(kept)} samples')
check(all(len(l) == 85 for l in lines), 'each line is 85 characters after the %')
check(all(0x30 <= ord(c) <= 0x6F for l in lines for c in l[1:]), 'six-bit characters only')
check(all(d is not None for d in dec), 'every line decodes')
check(all(d[0] == '0123456789ABCDEF'[i & 15] for i, d in enumerate(dec)), 'the counter runs 0-F')


def snr(a, b):
    s = sum(x * x for x in a)
    n = sum((x - y) ** 2 for x, y in zip(a, b))
    return 99.0 if n == 0 else 10 * math.log10(max(s, 1) / n)


got = [v for d in dec for v in d[1]]
parts = {'loud sweep': (0, 3600), 'quiet': (4500, 7200), 'very loud': (7800, 12000)}   # 6 kHz samples, settled
for name, (a, b) in parts.items():
    q = snr(kept[a:b], got[a:b])
    check(q > 15, f'{name}: {q:.1f} dB')
# a line on its own (the ones before it lost): the same samples as in the stream
alone = json.loads(subprocess.run(['node', '--input-type=module', '-e', JS], input=json.dumps(lines[50:51]), check=True,
                                  capture_output=True, text=True, cwd=ROOT).stdout)[0][1]
check(alone == dec[50][1], 'a line decodes the same without the ones before it')
print('ALL OK' if not bad else f'{bad} FAILED')
sys.exit(1 if bad else 0)
