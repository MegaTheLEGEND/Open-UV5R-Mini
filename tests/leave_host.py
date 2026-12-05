#!/usr/bin/env python3
r"""Build and run tests/leave_host.c (app/apptx.c with stand-in radio and FMTX layers), and check that app.c calls
it where it has to: after an app's leave(), when an app is evicted, and from the tick.

    python tests/leave_host.py

Needs a host gcc (MSYS2 mingw64 on Windows: put C:\msys64\mingw64\bin on PATH).
"""
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def body(text, sig):
    """The function's text, from its signature to the closing brace at the start of a line."""
    i = text.index(sig)
    j = text.index('\n}\n', i)
    return text[i:j]


def main():
    out = os.path.join(ROOT, 'build', 'host')
    os.makedirs(out, exist_ok=True)
    exe = os.path.join(out, 'leave_host.exe' if os.name == 'nt' else 'leave_host')
    env = dict(os.environ, TMPDIR=out, TEMP=out, TMP=out)   # gcc's temporary files here, not wherever make points
    r = subprocess.run(['gcc', '-std=c11', '-O1', '-Wall', '-Wextra', '-Werror', '-DAPP_FMTX_ENABLE=1',
                        '-I', os.path.join(ROOT, 'src'), '-I', os.path.join(ROOT, 'tests', 'stubs'),
                        os.path.join(ROOT, 'tests', 'leave_host.c'),
                        os.path.join(ROOT, 'src', 'app', 'apptx.c'), '-o', exe], env=env, capture_output=True, text=True)
    if r.returncode != 0:
        print(r.stdout + r.stderr)
        print('FAIL: left_host.c did not build')
        return 1
    rc = subprocess.run([exe], env=env).returncode

    with open(os.path.join(ROOT, 'src', 'app', 'app.c'), encoding='utf-8') as f:
        app = f.read().replace('\r\n', '\n')

    def ok(cond, what):
        print('%s %s' % ('ok  ' if cond else 'FAIL', what))
        return 0 if cond else 1

    # app_leave: the app's leave() first, the system's cleanup after it
    leave = body(app, 'static void app_leave(')
    i, j = leave.find('a->leave();'), leave.find('APPTX_End();')
    rc |= ok(0 <= i < j, 'app.c: app_leave ends the transmission after the app\'s leave()')
    rc |= ok('s_bg != a' in leave, 'app.c: app_leave leaves the background app\'s own transmitter alone')
    rc |= ok('APPTX_End();' in body(app, 'void APP_Evicted('), 'app.c: APP_Evicted ends the transmission')
    rc |= ok('APPTX_Tick(APP_TICK_MS, app_tx, gStock.raw[SET_TOT])' in app and 'APPTX_Guard();' in app,
             'app.c: the tick runs the ceiling and the PA guard')
    rc |= ok('bool app_tx = (s_app != 0 || s_bg != 0) && !s_ptt_down && !s_tail_ms && !s_eot;' in app,
             "app.c: only an app's own transmission is the ceiling's (not PTT, the tail or the PTT-ID code)")
    rc |= ok(re.search(r'^\tAPPTX_Guard\(', app, re.M) is not None, 'app.c: the PA guard is called with no condition around it')

    if rc:
        print('FAIL')
    return 1 if rc else 0


if __name__ == '__main__':
    sys.exit(main())
