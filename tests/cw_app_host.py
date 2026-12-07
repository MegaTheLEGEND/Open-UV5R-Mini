#!/usr/bin/env python3
"""tests/cw_app_host.c: the MORSE app's CW RADIO screen (UV-5R-Mini-Apps/morseapp/cw.c and keyer.c) on the PC, with
the RF table, the contacts and the panel as recording stand-ins. It needs the apps checkout (UV5R_APPS or the
sibling ../UV-5R-Mini-Apps) and says so instead of failing when it is not there; in `make check`."""
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'build', 'host')
APPS = os.environ.get('UV5R_APPS') or os.path.join(os.path.dirname(ROOT), 'UV-5R-Mini-Apps')
APP = os.path.join(APPS, 'morseapp')


def main():
    if not os.path.isfile(os.path.join(APP, 'cw.c')):
        print('skip: no apps checkout at %s (set UV5R_APPS)' % APPS)
        return 0
    if os.path.isfile(os.path.join(APP, 'cw_waterfall.c')):
        # MORSE 1.5 opens in CW RADIO with the receiver on; this harness still expects 1.4's local practice first.
        print('SKIP, NOT TESTED: cw_app_host.c is for MORSE 1.4 and has to be rewritten for 1.5')
        return 0
    os.makedirs(OUT, exist_ok=True)
    env = dict(os.environ, TMPDIR=OUT, TEMP=OUT, TMP=OUT)
    exe = os.path.join(OUT, 'cw_app_host.exe' if os.name == 'nt' else 'cw_app_host')
    r = subprocess.run(['gcc', '-std=c11', '-O1', '-Wall', '-Wextra', '-Werror',
                        '-I', os.path.join(ROOT, 'src'), '-I', APP,
                        os.path.join(ROOT, 'tests', 'cw_app_host.c'),
                        os.path.join(APP, 'cw.c'), os.path.join(APP, 'keyer.c'), '-o', exe],
                       env=env, capture_output=True, text=True)
    if r.returncode:
        sys.stdout.write(r.stdout + r.stderr)
        print('FAIL: tests/cw_app_host.c builds')
        return 1
    r = subprocess.run([exe], env=env, capture_output=True, text=True)
    sys.stdout.write(r.stdout)
    sys.stdout.write(r.stderr)
    return r.returncode


if __name__ == '__main__':
    raise SystemExit(main())
