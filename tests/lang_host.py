#!/usr/bin/env python3
"""PC test of the translations (src/lang/): each word is one en.h has, fits its place and can be drawn.
python tests/lang_host.py"""
import os
import re
import sys

LANG = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'src', 'lang')


def words(name):
    with open(os.path.join(LANG, name), encoding='utf-8') as f:
        return re.findall(r'^#define (TR_\w+) "((?:[^"\\]|\\.)*)"(?: /\* max (\d+) \*/)?', f.read(), re.M)


def stored(x):
    return len(x.encode()) - sum('\u0400' <= c <= '\u04ff' for c in x)   # Cyrillic is one byte in the build


english = {k: int(n) for k, _, n in words('en.h')}
fails = 0
for name in sorted(f for f in os.listdir(LANG) if f not in ('en.h', 'lang.h', 'ru.h')):
    for key, text, _ in words(name):
        drawn = all(' ' <= c <= '_' or 'a' <= c <= 'z' or '\xc0' <= c <= '\xff' or '\u0410' <= c <= '\u042f' or c in 'ĄĆĘŁŃŚŹŻąćęłńśźżČĎĚŇŘŠŤŮŽčďěňřšťůžĞİŞ' for c in text.replace('\\n', ''))
        why = ('en.h has no such word' if key not in english else 'too long' if max(map(len, text.split('\\n'))) > english[key]
               else 'too many bytes for a line buffer' if max(stored(x) for x in text.split('\\n')) > 21
               else 'the fonts cannot draw it' if not drawn else None)
        if why:
            fails += 1
            print('FAIL %s %s "%s": %s' % (name, key, text, why))
# words that code joins or writes into: the finished line, in bytes (a missing word is the English one)
base = {k: t for k, t, _ in words('en.h')}
for name in sorted(f for f in os.listdir(LANG) if f not in ('lang.h', 'ru.h')):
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
print('lang_host: %s' % ('%d FAILED' % fails if fails else 'all passed'))
sys.exit(fails != 0)
