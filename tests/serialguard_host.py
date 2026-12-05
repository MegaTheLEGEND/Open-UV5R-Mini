#!/usr/bin/env python3
"""tests/serialguard_host.c: the cable guard (app/serialguard.c). An unplugged plug's isolated 00/FF is not a
session, a programming hello and a monitor command are, and the 40 ms and 500 ms windows are checked from both
sides. In `make check`; no layers are stubbed, the guard is the firmware's own file."""
import os
import subprocess

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'build', 'host')


def main():
    os.makedirs(OUT, exist_ok=True)
    env = dict(os.environ, TMPDIR=OUT, TEMP=OUT, TMP=OUT)     # Windows gcc: not C:\WINDOWS\'s temp
    exe = os.path.join(OUT, 'serialguard_host.exe' if os.name == 'nt' else 'serialguard_host')
    r = subprocess.run(['gcc', '-std=c11', '-O1', '-Wall', '-Wextra', '-Werror', '-I', os.path.join(ROOT, 'src'),
                        os.path.join(ROOT, 'tests', 'serialguard_host.c'),
                        os.path.join(ROOT, 'src', 'app', 'serialguard.c'), '-o', exe],
                       env=env, capture_output=True, text=True)
    if r.returncode:
        print(r.stdout + r.stderr)
        print('FAIL: tests/serialguard_host.c builds')
        return 1
    r = subprocess.run([exe], env=env, capture_output=True, text=True)
    print(r.stdout, end='')
    print('ok: every serial guard check' if r.returncode == 0 else 'FAIL: a serial guard check failed')
    return r.returncode


if __name__ == '__main__':
    raise SystemExit(main())
