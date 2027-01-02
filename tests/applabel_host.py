#!/usr/bin/env python3
"""app_label() of src/app/app.c (cut out, tests/applabel_host.c) with stand-ins: an app of the external flash that is
not in the run slot yet keeps its own name, not "FM广播" (MOD_FMRADIO is id 0, so a missing HeadOf must not read as it).

    python tests/applabel_host.py

Needs a host gcc.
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
    start = app.index('static const char *app_label(const AppDef_t *a)\n{')
    end = app.index('\n}\n', start) + 3
    with open(os.path.join(out, 'app_label.inc'), 'w', encoding='utf-8') as f:
        f.write(app[start:end])
    exe = os.path.join(out, 'applabel_host' + ('.exe' if os.name == 'nt' else ''))
    subprocess.run(['gcc', '-std=c11', '-O1', '-Wall', '-Wextra', '-Werror', '-I', out,
                    os.path.join(ROOT, 'tests', 'applabel_host.c'), '-o', exe], check=True)
    return subprocess.run([exe]).returncode


if __name__ == '__main__':
    sys.exit(main())
