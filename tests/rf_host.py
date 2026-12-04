#!/usr/bin/env python3
"""tests/rf_host.c: guarded RF (app/rf.c) grants, refusals, takeover, restore, overlay and sidetone; and the
mutation: the APP_RF predicate removed must fail the test. In make check."""
import os
import subprocess

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'build', 'host')


def read(*p):
    with open(os.path.join(ROOT, *p), encoding='utf-8') as f:
        return f.read().replace('\r\n', '\n')


def main():
    os.makedirs(OUT, exist_ok=True)
    env = dict(os.environ, TMPDIR=OUT, TEMP=OUT, TMP=OUT)
    rc = 0

    def ok(cond, what):
        nonlocal rc
        print('%s %s' % ('ok  ' if cond else 'FAIL', what))
        if not cond:
            rc = 1

    base = ['gcc', '-std=c11', '-O1', '-Wall', '-Wextra', '-Werror', '-I', os.path.join(ROOT, 'src')]
    src = [os.path.join(ROOT, 'tests', 'rf_host.c'), os.path.join(ROOT, 'src', 'app', 'rf.c')]
    exe = os.path.join(OUT, 'rf_host.exe' if os.name == 'nt' else 'rf_host')
    r = subprocess.run(base + src + ['-o', exe], env=env, capture_output=True, text=True)
    if r.returncode:
        print(r.stdout + r.stderr)
        ok(False, 'tests/rf_host.c builds')
        return 1
    r = subprocess.run([exe], env=env, capture_output=True, text=True)
    print(r.stdout, end='')
    ok(r.returncode == 0, 'app/rf.c: the RF test')

    # no new fn; the table is what SYS_Feature hands out and the baseline records it
    fns = [ln.split()[1].partition('=')[0] for ln in read('src', 'module', 'modules.def').splitlines()
           if ln.startswith('fn ')]
    ok(len(fns) == 209 and fns[-1] == 'SYS_Feature', 'modules.def: still 209 functions (%d)' % len(fns))
    fc = read('src', 'module', 'feature.c')
    ok('{ SYS_FEATURE_RF, &RF_FEATURE }' in fc, 'feature.c: the RF table is handed out')
    ok('table SYS_FEATURE_RF 5 1 9 40 size rev request prepare key release session overlay sidetone cancel why'
       in read('tools', 'api.baseline'), 'api.baseline: the RF table is recorded')
    ok('sizeof(RfFeature_t) == 40' in read('src', 'module', 'abi.h'), 'abi.h: the RF layout is pinned')

    # the mutation: without the predicate an undeclared app is granted, and the test must fail
    copy = os.path.join(OUT, 'rf_mut.c')
    s = read('src', 'app', 'rf.c')
    mut = s.replace('''	if (!MODULES_RfAllowed(s_rf.owner)) {
		why_set(REASON_NOT_RF);
		return false;
	}
''', '', 1)
    if mut == s:
        ok(False, 'mutation: the APP_RF predicate was not found')
    else:
        open(copy, 'w', encoding='utf-8').write(mut)
        mex = os.path.join(OUT, 'rf_mut.exe' if os.name == 'nt' else 'rf_mut')
        r = subprocess.run(base + [os.path.join(ROOT, 'tests', 'rf_host.c'), copy, '-o', mex],
                           env=env, capture_output=True, text=True)
        if r.returncode:
            print(r.stdout + r.stderr)
            ok(False, 'mutation builds')
        else:
            r = subprocess.run([mex], env=env, capture_output=True, text=True)
            ok(r.returncode != 0 and 'FAIL' in r.stdout,
               'mutation: without the APP_RF predicate the RF test fails')

    print('%s' % ('ok: every RF check' if rc == 0 else 'FAIL: a check failed'))
    return rc


if __name__ == '__main__':
    raise SystemExit(main())
