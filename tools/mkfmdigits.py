#!/usr/bin/env python3
"""Make src/app/fmdigits.inc: FM RADIO's large digits, drawn here from lines and arcs with smooth edges.

    python tools/mkfmdigits.py [--check]

Each digit is W x H pixels of 2 bits (how much of the pixel is lit: 0 to 3), rows one after the other, the first pixel
in a byte's lowest bits."""
import math
import sys
from pathlib import Path

OUT = Path(__file__).resolve().parents[1] / 'src' / 'app' / 'fmdigits.inc'
W, H, R = 15, 26, 1.75                   # the cell, and half the line's width
L, RT, T, B = 1.9, 13.1, 1.9, 24.1


def arc(cx, cy, rx, ry, a, b, n=40):     # degrees, 0 to the right, 90 down
    return [(cx + rx * math.cos(math.radians(a + (b - a) * i / n)), cy + ry * math.sin(math.radians(a + (b - a) * i / n)))
            for i in range(n + 1)]


SIX = [arc(7.5, 17.6, 5.6, 6.5, 0, 360), [(10.6, T), (6.2, 7.2), (3.2, 12.6), (1.9, 17.6)]]
DIGITS = [
    [arc(7.5, 7.5, 5.6, 5.6, 180, 360) + arc(7.5, 18.5, 5.6, 5.6, 0, 180) + [(L, 7.5)]],
    [[(3.4, 5.8), (8.6, T), (8.6, B)]],
    [arc(7.5, 7.5, 5.5, 5.6, 185, 385) + [(L, B), (RT, B)]],
    [arc(7.2, 7.3, 5.2, 5.4, 200, 450) + arc(7.2, 18.4, 5.8, 5.7, 270, 520)],
    [[(9.8, B), (9.8, T), (1.7, 17.8), (13.4, 17.8)]],
    [[(12.3, T), (3.5, T), (2.8, 12.2)] + arc(7.2, 17.3, 5.8, 6.8, 222, 520)],
    SIX,
    [[(L, T), (RT, T), (5.6, B)]],
    [arc(7.5, 7.4, 4.9, 5.5, 0, 360), arc(7.5, 18.4, 5.6, 5.7, 0, 360)],
    [[(15 - x, 26 - y) for x, y in s] for s in SIX],
]


def dist(px, py, a, b):
    dx, dy = b[0] - a[0], b[1] - a[1]
    n = dx * dx + dy * dy
    t = max(0.0, min(1.0, ((px - a[0]) * dx + (py - a[1]) * dy) / n)) if n else 0.0
    return math.hypot(px - a[0] - t * dx, py - a[1] - t * dy)


def cell(strokes):
    lines = [(s[i], s[i + 1]) for s in strokes for i in range(len(s) - 1)]
    px = []
    for y in range(H):
        for x in range(W):
            d = min(dist(x + .5, y + .5, a, b) for a, b in lines)
            px.append(max(0, min(3, int((R + .5 - d) * 3 + .5))))
    px += [0] * (-len(px) % 4)
    return [px[i] | px[i + 1] << 2 | px[i + 2] << 4 | px[i + 3] << 6 for i in range(0, len(px), 4)]


def generate():
    rows = ['/* Made by tools/mkfmdigits.py: do not edit. */', '#define DIGIT_W %du' % W, '#define DIGIT_H %du' % H,
            'static const uint8_t DIGITS[10][%d] = {' % ((W * H + 3) // 4)]
    for n, s in enumerate(DIGITS):
        b = cell(s)
        rows.append('\t{ /* %d */' % n)
        rows += ['\t\t' + ' '.join('0x%02X,' % v for v in b[i:i + 16]) for i in range(0, len(b), 16)]
        rows.append('\t},')
    return '\n'.join(rows + ['};', ''])


if __name__ == '__main__':
    text = generate()
    if '--check' in sys.argv:
        if not OUT.exists() or OUT.read_text(encoding='ascii') != text:
            raise SystemExit('fmdigits.inc is stale: run python tools/mkfmdigits.py')
        print('fmdigits.inc: up to date')
    else:
        OUT.write_text(text, encoding='ascii', newline='\n')
