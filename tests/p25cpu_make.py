#!/usr/bin/env python3
"""tests/p25cpu_app.c as one file, with the P25 receiver (UV-5R-Mini-Apps/p25fm/c4fm.h, c4fm.c; cloned next to this repository or
in UV5R_APPS) put in after its includes: build/tmp/p25cpu.c, for the Make page or node's own build.
    python tests/p25cpu_make.py [--soft]
The receiver is compiled for the CPU's float unit (target arch=r3, the add, subtract, multiply and divide the stock firmware uses
too); --soft leaves it to the float library, to compare."""
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
APPS = os.environ.get('UV5R_APPS') or os.path.join(os.path.dirname(ROOT), 'UV-5R-Mini-Apps')
A = os.path.join(APPS, 'p25fm')
app = open(os.path.join(ROOT, 'tests', 'p25cpu_app.c'), encoding='utf-8').read()
h = open(os.path.join(A, 'c4fm.h'), encoding='utf-8').read()
c = open(os.path.join(A, 'c4fm.c'), encoding='utf-8').read().replace('#include "c4fm.h"\n', '')
c = c.replace('void *memset(void *to, int v, __SIZE_TYPE__ n);\n', '')
if '--soft' not in sys.argv:
    c = '#pragma clang attribute push (__attribute__((target("arch=r3"))), apply_to = function)\n' + c + '#pragma clang attribute pop\n'
    app = app.replace('Put(b, "@p25 room ")', 'Put(b, "@p25 fpu room ")')
mark = '#include "driver/system.h"\n'
assert app.count(mark) == 1
out = os.path.join(ROOT, 'build', 'tmp', 'p25cpu.c')
os.makedirs(os.path.dirname(out), exist_ok=True)
open(out, 'w', encoding='utf-8', newline='\n').write(app.replace(mark, mark + h + c))
print(out)
