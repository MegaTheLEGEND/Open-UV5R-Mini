#!/usr/bin/env python3
"""src/module/abi.h, compiled: the layout of what an app sees does not change under it.

    python tests/abi_host.py

Compiles abi.h as a 32-bit target (the radio's pointers are 4 bytes) and then, on a copy of src/, adds a field to each
struct in turn: every one must stop the build. Without a 32-bit compiler the header is still compiled, but abi.h's
size asserts never fire, so the mutation checks are skipped (they would pass or fail for the wrong reason) and the
structs with pointers are left to a radio build.
"""
import os
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'build', 'abi')
PROBE = r"""#include <stddef.h>
#include <stdint.h>
#if __SIZEOF_POINTER__ != 4
#error not 32-bit
#endif
int main(void) { return 0; }
"""

fails = 0


def ok(cond, what):
    global fails
    print('%s %s' % ('ok  ' if cond else 'FAIL', what))
    if not cond:
        fails += 1


def skip(what):
    print('skip %s' % what)


def gcc(src, include, bits32=True):
    a = ['gcc', '-std=c11', '-Wall', '-Wextra', '-fsyntax-only', '-I', include, src]
    if bits32:
        a[1:1] = ['-m32']
    return subprocess.run(a, capture_output=True, text=True)


def main():
    os.makedirs(OUT, exist_ok=True)
    probe = os.path.join(OUT, 'probe.c')
    with open(probe, 'w', encoding='utf-8', newline='\n') as f:
        f.write(PROBE)
    bits32 = gcc(probe, os.path.join(ROOT, 'src')).returncode == 0
    if not bits32:
        print('note: no 32-bit compile here: the structs with pointers are checked on a radio build only')

    check = os.path.join(OUT, 'abi_check.c')
    with open(check, 'w', encoding='utf-8', newline='\n') as f:
        f.write('#include "module/abi.h"\n\nint main(void)\n{\n\treturn 0;\n}\n')

    r = gcc(check, os.path.join(ROOT, 'src'), bits32)
    ok(r.returncode == 0, 'src/module/abi.h compiles against the structs as they are now')
    if r.returncode != 0:
        print(r.stderr)

    # the tool's list, and where each struct is declared
    r = subprocess.run([sys.executable, os.path.join(ROOT, 'tools', 'mkapi.py'), '--abi-list'],
                       capture_output=True, text=True)
    if r.returncode != 0:
        print(r.stdout + r.stderr)
        return 1
    types = [ln.split() for ln in r.stdout.splitlines() if ln.strip()]

    src = os.path.join(OUT, 'src')
    if os.path.exists(src):
        shutil.rmtree(src)
    shutil.copytree(os.path.join(ROOT, 'src'), src)

    if not bits32:
        skip('a field added to each of the %d structs in the ABI list: abi.h asserts their sizes only in a 32-bit build'
             % len(types))
    for name, header in ([] if not bits32 else types):
        p = os.path.join(src, header)
        with open(p, encoding='utf-8') as f:
            orig = f.read()
        i = orig.index('} %s;' % name)
        j = orig.rindex('typedef struct', 0, i)
        k = orig.index('{', j) + 1
        with open(p, 'w', encoding='utf-8', newline='\n') as f:
            f.write(orig[:k] + ' uint32_t abi_probe;' + orig[k:])
        r = gcc(check, src, bits32)
        ok(r.returncode != 0, 'a field added to %s (%s) stops the build' % (name, header))
        with open(p, 'w', encoding='utf-8', newline='') as f:
            f.write(orig)

    # a size-preserving change: two members swapped. The size assert alone cannot see it, so this is what proves the
    # offsets in the generated header are load-bearing.
    swaps = [
        ('app/input.h', 'InputEdge_t', 'uint8_t  contact;', 'bool     down;'),
        ('app/input.h', 'InputFeature_t', 'uint32_t (*down)(void);', 'uint8_t  (*edges)(InputEdge_t *out, uint8_t max);'),
    ]
    if not bits32:
        skip('two members of a struct swapped, the size unchanged: the same reason')
    for header, name, a, b in ([] if not bits32 else swaps):
        p = os.path.join(src, header)
        with open(p, encoding='utf-8') as f:
            orig = f.read()
        ia, ib = orig.index(a), orig.index(b)
        la = orig[orig.rindex('\n', 0, ia) + 1:orig.index('\n', ia) + 1]
        lb = orig[orig.rindex('\n', 0, ib) + 1:orig.index('\n', ib) + 1]
        with open(p, 'w', encoding='utf-8', newline='') as f:
            f.write(orig.replace(la, '\x00').replace(lb, la).replace('\x00', lb))
        r = gcc(check, src, bits32)
        ok(r.returncode != 0, 'two members of %s swapped (same sizes, same total) stop the build' % name)
        with open(p, 'w', encoding='utf-8', newline='') as f:
            f.write(orig)

    r = gcc(check, os.path.join(ROOT, 'src'), bits32)
    ok(r.returncode == 0, 'the copy put back: the header compiles again')

    print('FAIL: %d' % fails if fails else 'all ok')
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
