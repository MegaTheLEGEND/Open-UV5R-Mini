#!/usr/bin/env python3
"""The phone app's icons (web/img/app-*.png): our own drawing, a hand-held radio. Needs Pillow; run it only to change them."""
import os
from PIL import Image, ImageDraw

OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'img')


def icon(size, pad):
    n = size * 4
    im = Image.new('RGB', (n, n), '#1d5a7e')
    d = ImageDraw.Draw(im)
    u = n * (1 - 2 * pad) / 100

    def box(x, y, w, h, r, c):
        o = n * pad
        d.rounded_rectangle([o + x * u, o + y * u, o + (x + w) * u, o + (y + h) * u], r * u, fill=c)
    box(60, 4, 9, 34, 4, '#131715')              # aerial
    box(33, 20, 9, 14, 3, '#59645f')             # knob
    box(26, 29, 48, 67, 7, '#131715')            # body
    box(32, 36, 36, 22, 3, '#c9d6c3')            # screen
    box(36, 41, 22, 4, 1, '#1f2a1c')
    box(36, 49, 14, 4, 1, '#1f2a1c')
    for r in range(3):                           # keys
        for c in range(3):
            box(33 + c * 12.2, 64 + r * 9.5, 9.6, 6.2, 2, '#95a19b')
    return im.resize((size, size), Image.LANCZOS)


for name, size, pad in (('app-192', 192, .06), ('app-512', 512, .06), ('app-mask', 512, .16), ('app-180', 180, .08)):
    icon(size, pad).quantize(64).save(os.path.join(OUT, name + '.png'), optimize=True)
