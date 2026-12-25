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


english = {k: int(n) for k, _, n in words('en.h')}
fails = 0
for name in sorted(f for f in os.listdir(LANG) if f not in ('en.h', 'lang.h')):
    for key, text, _ in words(name):
        drawn = all(' ' <= c <= '_' or 'a' <= c <= 'z' or '\xc0' <= c <= '\xff' or c in 'ĄĆĘŁŃŚŹŻąćęłńśźżČĎĚŇŘŠŤŮŽčďěňřšťůž' for c in text.replace('\\n', ''))
        why = ('en.h has no such word' if key not in english else 'too long' if max(map(len, text.split('\\n'))) > english[key]
               else 'too many bytes for a line buffer' if max(len(x.encode()) for x in text.split('\\n')) > 21
               else 'the fonts cannot draw it' if not drawn else None)
        if why:
            fails += 1
            print('FAIL %s %s "%s": %s' % (name, key, text, why))
print('lang_host: %s' % ('%d FAILED' % fails if fails else 'all passed'))
sys.exit(fails != 0)
