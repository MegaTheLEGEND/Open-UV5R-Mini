#!/usr/bin/env python3
"""The PC side of P25 LIVE (tests/p25live_app.c, open on the radio; RADIO=COM4 or socket://...).
    python tests/p25live.py time [WORD ...]          the converter: time per conversion and a quiet block, for each control word
    python tests/p25live.py grab F BLOCKS OUT.wav    listen on F (MHz), BLOCKS blocks of 24 000 a second into a WAV (gaps between
                                                     blocks), then the level and where the sound is, by frequency
    python tests/p25live.py live F SECONDS           the P25 receiver on the radio, on the wire, for that long
F 0: the receiver as it is (no listening)."""
import os, subprocess, sys, time, wave
import numpy as np
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import radiomon


def send(c, t=8):
    for _ in range(3):
        try:
            r = radiomon.send(c, t)
        except OSError as e:
            r = str(e)
        if '@ok' in r:
            return r.split('\n')[0].strip()
        time.sleep(.3)
    sys.exit('%s: %s' % (c, r))


def tune(mhz):
    send('app k 74')                     # 0x004A: about 4 us a conversion, as steady as 0xF04E (measured on one radio)
    if mhz:
        print(send('app f %d' % round(mhz * 1e5)))
        time.sleep(1)
    else:
        print(send('app x'))


def grab(mhz, blocks, out):
    tune(mhz)
    data = []
    for k in range(blocks):
        r = send('app c 24000', 10)
        n = int(r.split(' n ')[1].split()[0])
        us = int(r.split(' us ')[1].split()[0])
        if k == 0:
            print(r, ' -> %.0f a second' % (n * 1e6 / us))
        for i in range((n + 27) // 28):
            h = send('app h %d' % i).split()[2]
            data += [int(h[j:j + 3], 16) for j in range(0, len(h), 3)]
    x = np.array(data, float)
    with wave.open(out, 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(24000)
        w.writeframes(((x - 512) * 64).astype('<i2').tobytes())
    x -= x.mean()
    seg = 2048
    S = sum(np.abs(np.fft.rfft(x[i:i + seg] * np.hanning(seg))) ** 2 for i in range(0, len(x) - seg + 1, seg))
    f = np.fft.rfftfreq(seg, 1 / 24000)
    tot = S[f > 20].sum()
    print('%s: %d samples, sd %.1f of 1023' % (out, len(data), x.std()))
    print('  share: ' + '  '.join('%d-%d Hz %d%%' % (a, b, 100 * S[(f >= a) & (f < b)].sum() / tot)
                                  for a, b in ((20, 100), (100, 300), (300, 1000), (1000, 3000), (3000, 6000), (6000, 12000))))


def main():
    p = subprocess.Popen([sys.executable, os.path.join(ROOT, 'tools', 'radiomon.py'), 'serve', '--port', os.environ.get('RADIO', 'COM4')],
                         stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, cwd=ROOT)
    try:
        for _ in range(25):
            time.sleep(1)
            try:
                if 'pong' in radiomon.send('ping', 3):
                    break
            except OSError:
                pass
        a = sys.argv[1:]
        if a[0] == 'time':
            for w in a[1:] or ['61518']:
                print(send('app k %s' % w), send('app t'), send('app c 2000'))
        elif a[0] == 'grab':
            grab(float(a[1]), int(a[2]), a[3])
        elif a[0] == 'live':
            tune(float(a[1]))
            print(send('app l %d' % int(a[2]), int(a[2]) + 10))
    finally:
        p.kill()
        p.wait()


if __name__ == '__main__':
    main()
