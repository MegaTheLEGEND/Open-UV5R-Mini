#!/usr/bin/env python3
"""tests/rf_cleanup_host.c: the phase-4 RF/INPUT cleanup, including the real TOT timer and app response, and EXIT through an app that stopped using the session (in make check)."""
import os
import re
import subprocess

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'build', 'host')


def main():
    os.makedirs(OUT, exist_ok=True)
    env = dict(os.environ, TMPDIR=OUT, TEMP=OUT, TMP=OUT)
    exe = os.path.join(OUT, 'rf_cleanup_host.exe' if os.name == 'nt' else 'rf_cleanup_host')
    cmd = ['gcc', '-std=c11', '-O1', '-Wall', '-Wextra', '-Werror', '-I', os.path.join(ROOT, 'src'),
           os.path.join(ROOT, 'tests', 'rf_cleanup_host.c'), os.path.join(ROOT, 'src', 'app', 'rf.c'),
           os.path.join(ROOT, 'src', 'app', 'input.c'), os.path.join(ROOT, 'src', 'app', 'apptx.c'),
           os.path.join(ROOT, 'src', 'app', 'tot.c'), '-o', exe]
    r = subprocess.run(cmd, env=env, capture_output=True, text=True)
    if r.returncode:
        print(r.stdout + r.stderr)
        print('FAIL: tests/rf_cleanup_host.c did not build')
        return 1
    r = subprocess.run([exe], env=env, capture_output=True, text=True)
    print(r.stdout, end='')
    if r.returncode:
        print('FAIL: the RF cleanup test')
        return 1

    app = open(os.path.join(ROOT, 'src', 'app', 'app.c'), encoding='utf-8').read().replace('\r\n', '\n')

    def body(sig):
        i = app.index(sig)
        return app[i:app.index('\n}\n', i)]

    leave = body('static void app_leave(')
    evicted = body('void APP_Evicted(')
    i, j = leave.find('INPUT_Reset(a);'), leave.find('RF_Reset(a);')
    good = 0 <= i < j and 'IO_Reset(a);' in leave[i:j]
    print(('ok  ' if good else 'FAIL') + ' app.c app_leave releases the PTT claim before the radio')
    if not good:
        return 1
    i, j = evicted.find('INPUT_Reset(a);'), evicted.find('RF_Reset(a);')
    good = 0 <= i < j
    print(('ok  ' if good else 'FAIL') + ' app.c APP_Evicted releases the claim before the radio')
    if not good:
        return 1
    resets = [m.start() for m in re.finditer(r'RF_Reset\(', app)]
    wrong = [i for i in resets if 'INPUT_Reset' not in app[max(0, i - 600):i]]
    print(('ok  ' if len(resets) >= 4 and not wrong else 'FAIL')
          + ' app.c: every RF_Reset path (leave, evict, sleep, a call) follows INPUT_Reset')
    if len(resets) < 4 or wrong:
        return 1
    tick = body('void APP_Tick(void)')
    good = ('TOT_AppTick(&s_tx_ms, &s_tot_left_s, RADIO_State() == RADIO_TX' in tick
            and 'app/tot.h' in app)
    print(('ok  ' if good else 'FAIL') + ' app.c APP_Tick calls the TOT_AppTick entry point (wiring only; behaviour is host-run)')
    if not good:
        return 1
    print('ok: every RF cleanup check')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
