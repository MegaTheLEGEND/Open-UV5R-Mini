#!/usr/bin/env python3
"""The phase-5 new-contributor test: follow MAKE-APPS.md's "Adding an API entry" in a scratch copy.

    python tests/api_scratch_host.py

It takes the documented route only: append a `fn` at the end of modules.def, run `tools/mkapi.py --check` (the
append passes and asks for the release step), then break the documented order by inserting it before an existing
entry and expect the same command to fail. The real modules.def and api.baseline are never written.
"""
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEF = os.path.join(ROOT, 'src', 'module', 'modules.def')
BASE = os.path.join(ROOT, 'tools', 'api.baseline')
TOOL = os.path.join(ROOT, 'tools', 'mkapi.py')
OUT = os.path.join(ROOT, 'build', 'api_scratch')
DOC = os.path.join(ROOT, 'docs', 'MAKE-APPS.md')

fails = 0


def ok(cond, what):
    global fails
    print('%s %s' % ('ok  ' if cond else 'FAIL', what))
    if not cond:
        fails += 1


def check(text, name):
    os.makedirs(OUT, exist_ok=True)
    p = os.path.join(OUT, name)
    with open(p, 'w', encoding='utf-8', newline='\n') as f:
        f.write(text)
    r = subprocess.run([sys.executable, TOOL, '--api-baseline-check', '--def', p, '--baseline', BASE],
                       capture_output=True, text=True)
    return r.returncode, r.stdout + r.stderr


def main():
    doc = open(DOC, encoding='utf-8').read().replace('\r\n', '\n')
    for phrase in ('Adding an API entry', 'Append a `fn NAME` line at the end',
                   'python tools/mkapi.py --check', 'python tools/mkapi.py --release'):
        ok(phrase in doc, 'the doc has: ' + phrase)

    src = open(DEF, encoding='utf-8').read().replace('\r\n', '\n')
    lines = src.splitlines(True)
    last = max(i for i, ln in enumerate(lines) if ln.startswith('fn '))

    # The real tree's check (the step make check runs) is clean before the scratch edits.
    r = subprocess.run([sys.executable, TOOL, '--check'], capture_output=True, text=True)
    ok(r.returncode == 0, 'the real modules.def passes mkapi.py --check')

    # The documented append: passes, and says the release step is due.
    appended = lines[:last + 1] + ['fn ZZZ_SCRATCH\n'] + lines[last + 1:]
    rc, out = check(''.join(appended), 'append.def')
    ok(rc == 0 and 'release step' in out and 'ZZZ_SCRATCH' in out,
       'a fn appended with only the doc: passes, release step named')

    # The order the doc forbids: inserting before an existing fn.
    inserted = lines[:last] + ['fn ZZZ_SCRATCH\n'] + lines[last:]
    rc, out = check(''.join(inserted), 'insert.def')
    ok(rc != 0 and 'moved, renamed or removed' in out,
       'inserted before the last entry: fails, as the doc says')

    print('FAIL: %d' % fails if fails else 'all ok')
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
