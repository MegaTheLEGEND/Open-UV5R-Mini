#!/usr/bin/env python3
"""Pieces of the main loop (src/app/app.c, cut out) with stand-ins: a partly typed entry is dropped, a BUTTON MAP
action goes to the active side, and a channel's change waits for the key to be let go (tests/app_keys_host.c).

    python tests/app_keys_host.py

Needs a host gcc (MSYS2 mingw64 on Windows: put C:\\msys64\\mingw64\\bin on PATH).
"""
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def main():
    out = os.path.join(ROOT, 'build', 'host')
    os.makedirs(out, exist_ok=True)
    with open(os.path.join(ROOT, 'src', 'app', 'app.c'), encoding='utf-8') as f:
        app = f.read().replace('\r\n', '\n')

    def cut(first, last):
        i = app.index(first)
        j = app.index(last, app.index(last, i)) + len(last)
        return app[i:j]

    entry = cut('#define ENTRY_DONE_MS', 'changed();\n\t}\n}\n')
    key_do = cut('static void key_do(int k)\n{', '\tkey_action(a);\n}\n')
    keep = cut('#if SETTINGS_ENABLE_SAVE\n/* A channel\'s change not written yet.', 'static void channel_keep(void) { channel_keep_as(false); }\n')
    with open(os.path.join(out, 'app_keys.h'), 'w', encoding='utf-8') as f:
        f.write(entry + keep + key_do)
    for call in ('\tentry_tick();\n', '\tif (s_key_held == KEY_INVALID)\n\t\tchannel_flush();\n'):
        if call not in app:
            print('FAIL app.c does not have %r' % call)
            return 1
    exe = os.path.join(out, 'app_keys_host' + ('.exe' if os.name == 'nt' else ''))
    flags = ['-Dsection(x)=unused'] if sys.platform == 'darwin' else []
    subprocess.run(['gcc', '-std=c11', '-O1', '-Wall', '-Wextra', '-Werror', *flags, '-DSETTINGS_ENABLE_SAVE=1',
                    '-I', os.path.join(ROOT, 'src'), '-I', out, os.path.join(ROOT, 'tests', 'app_keys_host.c'),
                    '-o', exe], check=True)
    return subprocess.run([exe]).returncode


if __name__ == '__main__':
    sys.exit(main())
