#!/usr/bin/env python3
r"""Build and run tests/input_host.c (app/input.c: contacts, edges, claims), and check that app.c keeps the promises
the feature makes: the claims end with the app, a claimed PTT is not the radio's, and a claimed key is not delivered.

    python tests/input_host.py

Needs a host gcc (MSYS2 mingw64 on Windows: put C:\msys64\mingw64\bin on PATH).
"""
import os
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
    exe = os.path.join(out, 'input_host.exe' if os.name == 'nt' else 'input_host')
    env = dict(os.environ, TMPDIR=out, TEMP=out, TMP=out)
    r = subprocess.run(['gcc', '-std=c11', '-O1', '-Wall', '-Wextra', '-Werror',
                        '-I', os.path.join(ROOT, 'src'),
                        os.path.join(ROOT, 'tests', 'input_host.c'),
                        os.path.join(ROOT, 'src', 'app', 'input.c'), '-o', exe],
                       env=env, capture_output=True, text=True)
    if r.returncode != 0:
        print(r.stdout + r.stderr)
        print('FAIL: input_host.c did not build')
        return 1
    rc = subprocess.run([exe], env=env).returncode

    with open(os.path.join(ROOT, 'src', 'app', 'app.c'), encoding='utf-8') as f:
        app = f.read().replace('\r\n', '\n')

    def ok(cond, what):
        print('%s %s' % ('ok  ' if cond else 'FAIL', what))
        return 0 if cond else 1

    rc |= ok('#include "app/input.h"' in app, 'app.c: the input feature is there')
    rc |= ok('INPUT_Tick(APP_TICK_MS, s_key_held, s_ptt_a, s_ptt_b);' in app,
             'app.c: the contacts are read every tick, after the keys')
    rc |= ok('ptt_a = ptt_a && !INPUT_Taken(INPUT_BIT(INPUT_PTT_A));' in app
             and 'ptt_b = ptt_b && !INPUT_Taken(INPUT_BIT(INPUT_PTT_B));' in app,
             'app.c: a claimed PTT (or one held since the app left) does not key the radio or leave the app')
    rc |= ok(app.index('s_ptt_a = ptt_a;') < app.index('ptt_a = ptt_a && !INPUT_Taken'),
             'app.c: the feature sees the contact before the claim takes it out of the radio\'s own handling')
    leave = body(app, 'static void app_leave(')
    bg = leave[leave.find('if (a && s_bg != a)'):]
    rc |= ok('INPUT_Reset();' in bg[:bg.find('\n\t}') + 3],
             'app.c: the claims end when the app leaves (and not when the background app is swapped out)')
    rc |= ok('INPUT_Reset();' in body(app, 'void APP_Evicted('),
             'app.c: the claims end when the app is evicted')
    rc |= ok('(unsigned)KEY_BASE(k) < 32u && INPUT_Taken(INPUT_BIT((unsigned)KEY_BASE(k)))' in app
             and 'k = KEY_INVALID;' in app,
             'app.c: a claimed key is the app\'s, not one for key() or the rest of the core')

    if rc:
        print('FAIL')
    return 1 if rc else 0


if __name__ == '__main__':
    sys.exit(main())
