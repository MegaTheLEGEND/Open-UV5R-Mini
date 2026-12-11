#!/usr/bin/env python3
r"""Build and run tests/theme_host.c (src/ui/theme.c against a fake external flash), and check the theme table is
where an app and the release step expect it.

    python tests/theme_host.py

Needs a host gcc (MSYS2 mingw64 on Windows: put C:\msys64\mingw64\bin on PATH).
"""
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def main():
    out = os.path.join(ROOT, 'build', 'host')
    os.makedirs(out, exist_ok=True)
    exe = os.path.join(out, 'theme_host.exe' if os.name == 'nt' else 'theme_host')
    env = dict(os.environ, TMPDIR=out, TEMP=out, TMP=out)
    # -DTHEME_DYNAMIC: the system's own build, where COLOR_* read gTheme (a module keeps the constants)
    r = subprocess.run(['gcc', '-std=c11', '-O1', '-Wall', '-Wextra', '-Werror', '-DTHEME_DYNAMIC',
                        '-I', os.path.join(ROOT, 'src'),
                        os.path.join(ROOT, 'tests', 'theme_host.c'),
                        os.path.join(ROOT, 'src', 'ui', 'theme.c'), '-o', exe],
                       env=env, capture_output=True, text=True)
    if r.returncode != 0:
        print(r.stdout + r.stderr)
        print('FAIL: theme_host.c did not build')
        return 1
    rc = subprocess.run([exe], env=env).returncode

    def read(*p):
        with open(os.path.join(ROOT, *p), encoding='utf-8') as f:
            return f.read().replace('\r\n', '\n')

    def ok(cond, what):
        print('%s %s' % ('ok  ' if cond else 'FAIL', what))
        return 0 if cond else 1

    # the table: the system hands it out, and the release step has it
    rc |= ok('{ SYS_FEATURE_THEME, &THEME_FEATURE }' in read('src', 'module', 'feature.c')
             and '#include "ui/theme.h"' in read('src', 'module', 'feature.c'),
             'feature.c: the theme table is one of the system\'s')
    rc |= ok('SYS_FEATURE_THEME 11u' in read('src', 'module', 'feature.h'), 'feature.h: id 11')
    rc |= ok('table SYS_FEATURE_THEME 11 3 8 36 size rev get set reset font_get font_set font_info sysfont_get sysfont_set'
             in read('tools', 'api.baseline'), 'api.baseline: the release records the table')
    rc |= ok('ui/theme.h' in read('src', 'app', 'userapp.h'), 'userapp.h: an app sees the colors')

    # the system image is the only thing that reads gTheme: a module and an app of the page keep the constants
    make = read('Makefile')
    rc |= ok('$(OBJ): CFLAGS += -DTHEME_DYNAMIC' in make,
             'Makefile: -DTHEME_DYNAMIC is the system\'s units')
    rc |= ok('THEME_DYNAMIC' not in read('features.mk'),
             'features.mk: no switch reaches the modules with it')
    rc |= ok('src/ui/theme.c' in read('sources.mk'), 'sources.mk: theme.c is in the system')

    if rc:
        print('FAIL')
    return 1 if rc else 0


if __name__ == '__main__':
    sys.exit(main())
