#!/usr/bin/env python3
"""Build and run tests/appdata_host.c: app/appdata.c over two 4 KB sectors of RAM and a stub clock.

    python tests/appdata_host.py

Needs a host gcc (MSYS2 mingw64 on Windows: put C:\\msys64\\mingw64\\bin on PATH).
"""
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def main():
    out = os.path.join(ROOT, 'build', 'host')
    os.makedirs(out, exist_ok=True)
    exe = os.path.join(out, 'appdata_host.exe' if os.name == 'nt' else 'appdata_host')
    env = dict(os.environ, TMPDIR=out, TEMP=out, TMP=out)
    r = subprocess.run(['gcc', '-std=c11', '-O1', '-Wall', '-Wextra', '-Werror',
                        '-I', os.path.join(ROOT, 'src'),
                        os.path.join(ROOT, 'tests', 'appdata_host.c'),
                        os.path.join(ROOT, 'src', 'app', 'appdata.c'), '-o', exe],
                       env=env, capture_output=True, text=True)
    if r.returncode != 0:
        print(r.stdout + r.stderr)
        print('FAIL: appdata_host.c did not build')
        return 1
    return subprocess.run([exe], env=env).returncode


if __name__ == '__main__':
    sys.exit(main())
