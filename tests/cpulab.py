#!/usr/bin/env python3
"""Drives CPU LAB (tests/cpulab_app.c, open on the radio) over the cable: sweeps the processor's FM receiver over everything its
synthesizer reaches and saves the levels.   python tests/cpulab.py COM4 map out.json [from_MHz to_MHz [step_kHz]]
    python tests/cpulab.py COM4 cmd "i" "f 100000"      single commands
tools/radiomon.py must not be running: this starts its own. A direct tuning only: LO = frequency - IF, VCO = 4 x N x LO."""
import json, os, subprocess, sys, time
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import radiomon
VCO = (3870.0, 4640.0)                                    # MHz: inside what one radio locked to
NS = range(15, 0, -1)


def plan(lo, hi, step, i_f):
    """[(N, first MHz, count)]: every frequency that some N reaches, by each N that reaches it"""
    out = []
    for n in NS:
        a, b = VCO[0] / 4 / n + i_f, VCO[1] / 4 / n + i_f
        a, b = max(a, lo), min(b, hi)
        k0, k1 = int(a / step + 0.9999), int(b / step)
        if k1 >= k0:
            out.append((n, k0 * step, k1 - k0 + 1))
    return out


def main():
    port, what = sys.argv[1], sys.argv[2]
    p = subprocess.Popen([sys.executable, os.path.join(ROOT, 'tools', 'radiomon.py'), 'serve', '--port', port],
                         stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    def ask(c, t=12):
        for _ in range(3):
            r = radiomon.send(c, t)
            if '@ok' in r:
                return [x for x in r.split('\n') if x.startswith('@') and x != '@ok']
            time.sleep(.4)
        raise SystemExit('%s: %s' % (c, r))
    try:
        for _ in range(25):
            time.sleep(1)
            try:
                if 'pong' in radiomon.send('ping', 3):
                    break
            except OSError:
                pass
        if what == 'cmd':
            for c in sys.argv[3:]:
                print('\n'.join(ask(c if c.split()[0] in ('key', 'state', 'screen') else 'app ' + c)))
            return
        out = sys.argv[3]
        lo, hi = (float(sys.argv[4]), float(sys.argv[5])) if len(sys.argv) > 5 else (60.0, 1200.0)
        step = float(sys.argv[6]) / 1000 if len(sys.argv) > 6 else 0.2
        i = ask('app i')[0].split()
        ifk = int(i[3]) / 1000
        pts, t0 = [], time.time()
        todo = plan(lo, hi, step, ifk)
        total = sum(c for _, _, c in todo)
        print('IF %.3f MHz, %d points' % (ifk, total), flush=True)
        for n, f0, cnt in todo:
            for k in range(0, cnt, 24):
                m = min(24, cnt - k)
                v = round((f0 + k * step - ifk) * 4 * n * 10000)
                r = ask('app s %d %d %d %d 8' % (n, v, round(step * 4 * n * 10000), m))
                cells = [x for l in r for x in l[3:].split()]
                assert len(cells) == m, r
                for j, c in enumerate(cells):
                    l, lev, hiss, mean, ab = (int(x) for x in c.split(':'))
                    pts.append([n, round(f0 + (k + j) * step, 4), l, lev, hiss, mean, ab])
            print('N %2d  %7.1f to %7.1f MHz  %5d points  %4.0f s' % (n, f0, f0 + (cnt - 1) * step, cnt, time.time() - t0), flush=True)
            json.dump(dict(if_mhz=ifk, columns='N MHz lock level hiss mean abs', points=pts), open(out, 'w'))
    finally:
        p.kill()
        p.wait()


main()
