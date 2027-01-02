#!/usr/bin/env python3
"""PC test of the translations (src/lang/): each word is one en.h has, fits its place and can be drawn.
The zh build draws Han from the 12 x 12 pack on the external flash (web/fonts/zh.bin, docs/CHINESE.md) and takes
its words from zh_rt.h (tools/mklang.py from zh.h and en.h).
python tests/lang_host.py"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LANG = os.path.join(ROOT, 'src', 'lang')
sys.path.insert(0, os.path.join(ROOT, 'tools'))


def words(name):
    with open(os.path.join(LANG, name), encoding='utf-8') as f:
        return re.findall(r'^#define (TR_\w+) "((?:[^"\\]|\\.)*)"(?: /\* max (\d+) \*/)?', f.read(), re.M)


def stored(x):
    return len(x.encode()) - sum('\u0400' <= c <= '\u04ff' for c in x)   # Cyrillic is one byte in the build


# The zh build draws its Han characters from the glyph pack on the external flash (web/fonts/zh.bin, made by
# tools/gen_cjkfont.py), which the page installs as an app of the shelf; a Han character is two six-px columns wide
# (docs/LANGUAGES.md). Fails if the pack is missing or is not a good pack.
try:
    import gen_cjkfont
    PACK = os.path.join(ROOT, 'web', 'fonts', 'zh.bin')
    HAN = set(gen_cjkfont.parse(open(PACK, 'rb').read())[0])
except (OSError, SystemExit) as e:
    print('FAIL web/fonts/zh.bin: %s' % e)
    print('lang_host: 1 FAILED')
    sys.exit(1)


def cols(x):
    return sum(2 if ord(c) >= 0x2e80 else 1 for c in x)


def drawn_ok(c, zh):
    return (' ' <= c <= '_' or 'a' <= c <= 'z' or '\xc0' <= c <= '\xff' or '\u0410' <= c <= '\u042f'
            or c in 'ĄĆĘŁŃŚŹŻąćęłńśźżČĎĚŇŘŠŤŮŽčďěňřšťůžĞİŞ'
            or (zh and ord(c) in HAN))


english = {k: int(n) for k, _, n in words('en.h')}
fails = 0
for name in sorted(f for f in os.listdir(LANG) if f.endswith('.h') and f not in ('en.h', 'lang.h', 'ru.h', 'zh_rt.h')):
    zh = name == 'zh.h'
    for key, text, _ in words(name):
        drawn = all(drawn_ok(c, zh) for c in text.replace('\\n', ''))
        width = cols if zh else len
        why = ('en.h has no such word' if key not in english else 'too long' if max(width(x) for x in text.split('\\n')) > english[key]
               else 'too many bytes for a line buffer' if max(stored(x) for x in text.split('\\n')) > 21
               else 'the fonts cannot draw it' if not drawn else None)
        if why:
            fails += 1
            print('FAIL %s %s "%s": %s' % (name, key, text, why))
# zh_rt.h is generated from zh.h and en.h: both words of every name, and the same list of names in TR_WORDS (the
# table in zhwords.c). The zh build shows zh.h's word with the pack, en.h's without (docs/CHINESE.md).
zhw = {k: t for k, t, _ in words('zh.h')}
rt = open(os.path.join(LANG, 'zh_rt.h'), encoding='utf-8').read()
rt_z = dict(re.findall(r'^#define (TR_\w+)_Z "((?:[^"\\]|\\.)*)"$', rt, re.M))
rt_e = dict(re.findall(r'^#define (TR_\w+)_E "((?:[^"\\]|\\.)*)"$', rt, re.M))
rt_n = int(re.search(r'^#define TR_ID_COUNT (\d+)$', rt, re.M).group(1))
rt_ids = ['TR_' + k for k in re.findall(r'\bTR_ID_(\w+)\b', re.search(r'^enum \{(.*?)^\}', rt, re.S | re.M).group(1))][:rt_n]
rt_list = re.findall(r'X\((TR_\w+)\)', re.search(r'^#define TR_WORDS\(X\)(.*?)^enum', rt, re.S | re.M).group(1))
for why, ok in (('zh.h and en.h do not make zh_rt.h: run python tools/mklang.py', rt_z == zhw and rt_e == {k: dict((a, b) for a, b, _ in words('en.h'))[k] for k in zhw}),
                ('TR_ID_COUNT is not the number of words', rt_n == len(zhw)),
                ('TR_WORDS and the ids differ', rt_list == rt_ids == list(zhw.keys()))):
    if not ok:
        fails += 1
        print('FAIL zh_rt.h %s' % why)
# words that code joins or writes into: the finished line, in bytes (a missing word is the English one)
base = {k: t for k, t, _ in words('en.h')}
for name in sorted(f for f in os.listdir(LANG) if f.endswith('.h') and f not in ('lang.h', 'ru.h', 'zh_rt.h')):
    w = dict(base, **{k: t for k, t, _ in words(name)})
    size = {k: stored(t) for k, t in w.items()}
    for why, ok in (('the pairing line with its two digits is over 21 bytes (app/btpair.c)',
                     size['TR_PAIRING_ON'] + 2 + size['TR_S_5_OFF'] <= 21),
                    ('TR_FULL_0_0V must end "0.0V" (the digits go there) and be at most 13 bytes',
                     w['TR_FULL_0_0V'].endswith('0.0V') and size['TR_FULL_0_0V'] <= 13),
                    ('TR_AFTER_USED is over 7 bytes (app.c copies 7)', size['TR_AFTER_USED'] <= 7)):
        if not ok:
            fails += 1
            print('FAIL %s %s' % (name, why))
# a fallback inside another word's #ifndef is skipped by every translation that has that word (issue 344)
depth = 0
for line in open(os.path.join(LANG, 'en.h'), encoding='utf-8'):
    depth += line.startswith('#if') - line.startswith('#endif')
    if line.startswith('#if') and depth > 1:
        fails += 1
        print('FAIL en.h nested: %s' % line.strip())
for name in sorted(f for f in os.listdir(LANG) if f.endswith('.h') and f not in ('en.h', 'lang.h')):
    keys = [l.split()[1] for l in open(os.path.join(LANG, name), encoding='utf-8') if l.startswith('#define TR_')]
    for key in sorted({k for k in keys if keys.count(k) > 1}):
        fails += 1
        print('FAIL %s %s is defined twice' % (name, key))
print('lang_host: %s' % ('%d FAILED' % fails if fails else 'all passed'))
sys.exit(fails != 0)
