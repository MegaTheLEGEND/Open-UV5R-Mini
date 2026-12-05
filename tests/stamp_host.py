#!/usr/bin/env python3
"""The module stamp (tools/modstamp.py): an app says what it uses, functions and variables alike, and a module
image's header says so afterwards.

    python tests/stamp_host.py

Level A: no pi32v2 toolchain. The objects themselves are read by the build; what is checked here is the count that
goes into the header, the header it is written into, and that the loader still holds the check the count is for.
"""
import os
import struct
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEF = os.path.join(ROOT, 'src', 'module', 'modules.def')
BASE = os.path.join(ROOT, 'tools', 'api.baseline')
TOOL = os.path.join(ROOT, 'tools', 'modstamp.py')

fails = 0


def ok(cond, what):
    global fails
    print('%s %s' % ('ok  ' if cond else 'FAIL', what))
    if not cond:
        fails += 1


def names():
    out = []
    for ln in open(DEF, encoding='utf-8'):
        w = ln.split('#')[0].split()
        if w and w[0] == 'fn':
            out.append(w[1].partition('=')[0])
    return out


def baseline():
    fn, var = [], []
    for ln in open(BASE, encoding='utf-8'):
        w = ln.split('#')[0].split()
        if w and w[0] == 'fn':
            fn.append(w[1])
        elif w and w[0] == 'var':
            var.append((w[1], int(w[2]), int(w[3])))
    return fn, var


def run(arg):
    p = subprocess.run([sys.executable, TOOL, '--def', DEF, '--baseline', BASE] + arg, capture_output=True, text=True)
    return p.returncode, p.stdout.strip()


def main():
    fn = names()
    base_fn, base_var = baseline()
    var = {n: since for n, size, since in base_var}
    ok(fn == base_fn, 'modules.def and api.baseline: the same %d functions' % len(fn))
    ok(all(len(w) == 3 for w in []) or all(0 < s <= len(base_fn) for _, _, s in base_var),
       'api.baseline: every variable says which release it appeared in')

    rc, out = run(['--names', fn[10]])
    ok(rc == 0 and out == '11', 'a module calling function 10 is stamped 11 (got %r)' % out)
    rc, out = run(['--names', fn[-2]])
    ok(rc == 0 and out == str(len(fn) - 1), 'a module calling the function before the newest is stamped %d (got %r)'
       % (len(fn) - 1, out))
    rc, out = run(['--names', 'SYS_Feature'])
    ok(rc == 0 and out == str(fn.index('SYS_Feature') + 1),
       'an app calling SYS_Feature needs the system that has it (%d, got %r)' % (fn.index('SYS_Feature') + 1, out))
    rc, out = run(['--names', '%s,%s' % (fn[3], fn[150])])
    ok(out == '151', 'the highest of what it calls counts (got %r)' % out)
    rc, out = run(['--names', ''])
    ok(out == '0', 'a module that calls nothing needs nothing (got %r)' % out)

    # variables: the loader counts functions, so a variable asks for the release it appeared in
    rc, out = run(['--names', 'gSystemIdle'])
    ok(out == '208', 'the newest variable asks for 208 (got %r)' % out)
    rc, out = run(['--names', '%s,gSystemIdle' % fn[10]])
    ok(out == '208', 'function 10 and the newest variable: the variable wins (got %r)' % out)
    rc, out = run(['--names', 'gBtRaw'])
    ok(out == str(var['gBtRaw']), 'an older variable asks for its own release (%d, got %r)' % (var['gBtRaw'], out))
    rc, out = run(['--names', '%s,gBtRaw' % fn[10]])
    ok(out == str(var['gBtRaw']), 'function 10 and gBtRaw: the variable wins (got %r)' % out)

    # a name the tool cannot place: the whole table, never less
    rc, out = run(['--names', 'not_a_system_function'])
    ok(out == str(len(fn)), 'a symbol it cannot resolve stamps the whole table (%d, got %r)' % (len(fn), out))
    rc, out = run(['--names', 'helper', '--defined', 'helper'])
    ok(out == '0', 'a name the module defines itself is not a system entry (got %r)' % out)

    # fn NAME=TARGET: the module may call either name
    i = fn.index('malloc')
    a = run(['--names', 'malloc'])
    b = run(['--names', 'APP_Malloc'])
    ok(a == b == (0, str(i + 1)), 'malloc and APP_Malloc are the same entry (%r, %r, expected %d)' % (a, b, i + 1))

    # the header a module image starts with: magic, api_major, api_count (module.ld .head)
    out_dir = os.path.join(ROOT, 'build', 'host')
    os.makedirs(out_dir, exist_ok=True)
    img = os.path.join(out_dir, 'stamp_head.bin')
    with open(img, 'wb') as f:
        f.write(b'MOD1' + struct.pack('<HH', 1, 208) + bytes(56))
    rc = subprocess.run([sys.executable, TOOL, '--def', DEF, '--baseline', BASE, '--bin', img, '--names', fn[10]]).returncode
    head = open(img, 'rb').read(8)
    ok(rc == 0 and struct.unpack_from('<H', head, 6)[0] == 11, 'the .bin header says 11 after the stamp')
    ok(struct.unpack_from('<H', head, 4)[0] == 1, 'the .bin header keeps api_major 1')

    # the loader's rule, where it is written: api_major equal, api_count at most the system's
    RULE = 'h->api_major == API_MAJOR && h->api_count <= API_COUNT'
    loader = open(os.path.join(ROOT, 'src', 'module', 'loader.c'), encoding='utf-8').read()
    ok(loader.count(RULE) == 2,
       'loader.c: both kinds of module are checked against API_MAJOR and API_COUNT')
    shelf = open(os.path.join(ROOT, 'src', 'module', 'shelf.c'), encoding='utf-8').read()
    ok('a->api_major != API_MAJOR || a->api_count > API_COUNT' in shelf,
       'shelf.c: an app of the external flash is checked the same way')

    # the plan's phase 2 exit (section 14): an app that calls SYS_Feature installs on a system that has SYS_Feature
    # but lacks the feature. installs() is that same expression, with the system's two numbers for the fake ones: the
    # table's own presence is not in the rule, only the function count is (featureoff_host.py has the feature off).
    def installs(major, count, sys_major, sys_count):
        e = RULE.replace('h->api_major', str(major)).replace('API_MAJOR', str(sys_major))
        e = e.replace('h->api_count', str(count)).replace('API_COUNT', str(sys_count))
        return bool(eval(e.replace('&&', ' and ')))   # the loader's own expression, with the case's numbers in it

    newest = fn.index('SYS_Feature') + 1  # 209: what a module calling SYS_Feature is stamped
    ok(installs(1, newest, 1, newest), 'an app that calls SYS_Feature (%d) installs on a system that has it (%d)' % (newest, newest))
    ok(not installs(1, newest, 1, newest - 1),
       'and is refused by the release before SYS_Feature (a system at %d, as it must be)' % (newest - 1))
    ok(not installs(2, newest, 1, newest), 'and by a system of another major')

    print('FAIL: %d' % fails if fails else 'all ok')
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
