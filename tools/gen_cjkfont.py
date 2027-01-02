#!/usr/bin/env python3
"""Make web/fonts/zh.bin: the Simplified Chinese glyph pack the radio installs from the web page (docs/CHINESE.md).

The glyphs come from Fusion Pixel 12px (SIL OFL 1.1), packed in a U5CF font image (the whole face: magic U5CF, u16
count, sorted u16 code points and 18-byte glyphs; the BA4KKG fork's tools/stock/font.bin is one, see
docs/CHINESE.md). tools/zh_glyphs.json lists the code points to keep: the characters the Simplified Chinese strings
use.

The pack is an app of the radio's shelf (module/shelf.h) that the menu hides (MOD_F_HIDDEN): the updater installs it
as any app of the external flash, with the same checks (map.h ModHead_t, at most MAP_BIG_LEN bytes), and the system
finds it again by its id and name (src/ui/extfont.h). Behind the app's header and name is the glyph table:

    0x68  PackHead_t: magic "ZHF1", version 1, count, block 32, index_off, table_off, glyphs_off
    index 4 bytes a block: u16 first code point, u16 offset of the block from table_off
    table a block: u16 first code point, then count-1 steps (one byte; 0xFF then u16 when a step is over 254)
    glyphs count x 18 bytes: bit i of byte i >> 3 is pixel (row = i / 12, column = i % 12)

    python tools/gen_cjkfont.py FONT_BIN          write web/fonts/zh.bin
    python tools/gen_cjkfont.py --check           check web/fonts/zh.bin against tools/zh_glyphs.json
    python tools/gen_cjkfont.py FONT_BIN --check  and that it is what FONT_BIN makes
"""
import hashlib
import json
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
GLYPHS = ROOT / 'tools' / 'zh_glyphs.json'
OUT = ROOT / 'web' / 'fonts' / 'zh.bin'

# Kept in step with src/module/map.h, src/module/shelf.h and src/ui/extfont.h.
MOD_MAGIC = 0x31444F4D        # "MOD1"
MAP_LAYOUT = 4
API_MAJOR = 1
MOD_F_HIDDEN, MOD_F_SHARED, MOD_F_RUN = 2, 4, 8
MAP_BIG = 0x01E6B000
MOD_RAM = 0x0002A900
SHELF_ID = 63                 # EXTFONT_SHELF_ID
SHELF_NAME = b'ZH FONT'
SHELF_VER = 0x0100
GLYPH_BYTES = 18
PACK_MAGIC = 0x3146485A       # "ZHF1"
PACK_VERSION = 1
PACK_BLOCK = 32
MAX_IMAGE = 0xC000
DEF_OFF, NAME_OFF, PACK_OFF = 0x40, 0x60, 0x68


def load(font_bin, cps_json):
    b = Path(font_bin).read_bytes()
    if b[:4] != b'U5CF':
        raise SystemExit('not a U5CF font image: %s' % font_bin)
    _ver, _gbytes, cnt, cp_off, g_off, _total, _crc, _res = struct.unpack('<HHIIIIII', b[4:32])
    cps = struct.unpack('<%dH' % cnt, b[cp_off:cp_off + 2 * cnt])
    index = {c: i for i, c in enumerate(cps)}
    need = sorted(set(json.loads(Path(cps_json).read_text(encoding='utf-8'))))
    missing = [c for c in need if c not in index]
    if missing:
        raise SystemExit('not in the font: ' + ' '.join('U+%04X' % c for c in missing[:20]))
    return need, [b[g_off + 18 * index[c]:g_off + 18 * index[c] + 18] for c in need]


def make(font_bin):
    """The pack's bytes, from the U5CF font image."""
    need, glyphs = load(font_bin, GLYPHS)
    return build(need, glyphs)


def build(need, glyphs):
    n = len(need)
    blocks = [need[i:i + PACK_BLOCK] for i in range(0, n, PACK_BLOCK)]
    index, table = bytearray(), bytearray()
    for blk in blocks:
        index += struct.pack('<HH', blk[0], len(table))
        table += struct.pack('<H', blk[0])
        for a, c in zip(blk, blk[1:]):
            d = c - a
            if d <= 254:
                table.append(d)
            else:
                table += struct.pack('<BH', 0xFF, d)
    index_off = PACK_OFF + 16
    table_off = index_off + len(index)
    glyphs_off = table_off + len(table)
    tail = n * GLYPH_BYTES
    if glyphs_off + tail > 0xFFFF:
        raise SystemExit('the pack is too big for 16-bit offsets')
    head = struct.pack('<IHHHHHH', PACK_MAGIC, PACK_VERSION, n, PACK_BLOCK, index_off, table_off, glyphs_off)
    size = glyphs_off + tail
    if size > MAX_IMAGE:
        raise SystemExit('the pack is %d bytes: an app may be at most %d' % (size, MAX_IMAGE))
    mod = struct.pack('<IHHIIIIIIBBBB IHH20s', MOD_MAGIC, API_MAJOR, 0, MAP_BIG + DEF_OFF, size,
                      MAP_BIG, MOD_RAM, MOD_RAM, MOD_RAM, SHELF_ID, MOD_F_RUN | MOD_F_SHARED | MOD_F_HIDDEN, 0, 0,
                      MAP_LAYOUT, SHELF_VER, 0, b'\0' * 20)
    app = struct.pack('<I28s', MAP_BIG + NAME_OFF, b'\0' * 28)
    name = SHELF_NAME + b'\0' + b'\0' * (PACK_OFF - NAME_OFF - len(SHELF_NAME) - 1)
    out = mod + app + name + head + bytes(index) + bytes(table) + b''.join(bytes(g) for g in glyphs)
    assert len(mod) == DEF_OFF and len(mod + app) == NAME_OFF and len(mod + app + name) == PACK_OFF
    assert len(out) == size
    return out


def parse(image):
    """The pack's code points and glyphs back from its bytes; SystemExit when it is not a good pack."""
    if len(image) < PACK_OFF + 16 or len(image) > MAX_IMAGE:
        raise SystemExit('zh.bin: not a pack image (%d bytes)' % len(image))
    magic, major, _count, def_, size, load_, dstart, dend, bend, sid, flags, units, zero, layout, ver, relocs, modes = \
        struct.unpack('<IHHIIIIIIBBBB IHH20s', image[:64])
    if magic != MOD_MAGIC or major != API_MAJOR or size != len(image) or layout != MAP_LAYOUT:
        raise SystemExit('zh.bin: not an app this system takes (ModHead_t)')
    if sid != SHELF_ID or flags != MOD_F_RUN | MOD_F_SHARED | MOD_F_HIDDEN or def_ != MAP_BIG + DEF_OFF \
            or load_ != MAP_BIG or not dstart == dend == bend == MOD_RAM or relocs or any(modes) or units or zero:
        raise SystemExit('zh.bin: the app header is not the one this pack keeps')
    if image[DEF_OFF:DEF_OFF + 4] != struct.pack('<I', MAP_BIG + NAME_OFF):
        raise SystemExit('zh.bin: the AppDef_t does not name the app')
    if image[NAME_OFF:NAME_OFF + len(SHELF_NAME) + 1] != SHELF_NAME + b'\0':
        raise SystemExit('zh.bin: the name is not %s' % SHELF_NAME.decode())
    pmagic, pver, n, block, index_off, table_off, glyphs_off = struct.unpack('<IHHHHHH', image[PACK_OFF:PACK_OFF + 16])
    nb = (n + PACK_BLOCK - 1) // PACK_BLOCK
    if pmagic != PACK_MAGIC or pver != PACK_VERSION or block != PACK_BLOCK or not n \
            or index_off != PACK_OFF + 16 or table_off != index_off + 4 * nb \
            or glyphs_off + n * GLYPH_BYTES != len(image):
        raise SystemExit('zh.bin: the pack header is damaged')
    offs = [struct.unpack('<HH', image[index_off + 4 * i:index_off + 4 * i + 4]) for i in range(nb)]
    cps, tpos, seen = [], table_off, 0
    for i, (first, off) in enumerate(offs):
        base = table_off + off
        if base != tpos or base + 2 > glyphs_off:
            raise SystemExit('zh.bin: block %d is not where the last one ended' % i)
        v = struct.unpack('<H', image[base:base + 2])[0]
        if v != first:
            raise SystemExit('zh.bin: block %d starts at U+%04X, the index says U+%04X' % (i, v, first))
        cps.append(v)
        p = base + 2
        for _ in range(min(PACK_BLOCK, n - seen) - 1):
            if p >= glyphs_off:
                raise SystemExit('zh.bin: block %d ends early' % i)
            d = image[p]
            p += 1
            if d == 0xFF:
                if p + 2 > glyphs_off:
                    raise SystemExit('zh.bin: block %d ends early' % i)
                d = struct.unpack('<H', image[p:p + 2])[0]
                p += 2
            v += d
            cps.append(v)
        seen += min(PACK_BLOCK, n - seen)
        tpos = p
    if tpos != glyphs_off or len(cps) != n or len(set(cps)) != n or cps != sorted(cps):
        raise SystemExit('zh.bin: the code points are not %d in order' % n)
    glyphs = [image[glyphs_off + GLYPH_BYTES * i:glyphs_off + GLYPH_BYTES * (i + 1)] for i in range(n)]
    return cps, glyphs


def check_file(font_bin=None):
    if not OUT.exists():
        raise SystemExit('missing %s - run python tools/gen_cjkfont.py FONT_BIN' % OUT.relative_to(ROOT))
    image = OUT.read_bytes()
    cps, _glyphs = parse(image)
    if cps != sorted(set(json.loads(GLYPHS.read_text(encoding='utf-8')))):
        raise SystemExit('zh.bin: stale - its characters are not those of tools/zh_glyphs.json')
    if font_bin and make(font_bin) != image:
        raise SystemExit('zh.bin: stale - not what %s makes' % font_bin)
    print('zh.bin: %d glyphs, %d bytes, sha256 %s' % (len(cps), len(image), hashlib.sha256(image).hexdigest()[:16]))


if __name__ == '__main__':
    args = [a for a in sys.argv[1:] if a != '--check']
    if len(args) > 1 or (not args and '--check' not in sys.argv):
        raise SystemExit('usage: python tools/gen_cjkfont.py FONT_BIN [--check] | python tools/gen_cjkfont.py --check')
    if '--check' in sys.argv:
        check_file(args[0] if args else None)
    else:
        OUT.parent.mkdir(parents=True, exist_ok=True)
        OUT.write_bytes(make(args[0]))
        print('wrote %s (%d bytes)' % (OUT.relative_to(ROOT), OUT.stat().st_size))
