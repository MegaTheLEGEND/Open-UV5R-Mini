#!/usr/bin/env python3
"""Runs the BT SPEAKER app's sink.c and sbcdec.c on the PC against a pretend phone (tests/sink_host.c): the search for the service, the
channels, AVDTP, and sound that ffmpeg encoded, in several qualities. The result is compared with ffmpeg's own decoder.

    python tests/sink_host.py

Skips without an apps checkout (UV5R_APPS, or next to this repository), gcc or ffmpeg.
"""
import math, os, shutil, struct, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def main():
    apps = os.environ.get('UV5R_APPS') or os.path.join(os.path.dirname(ROOT), 'UV-5R-Mini-Apps')
    d = os.path.join(apps, 'btspeaker')
    if not os.path.exists(os.path.join(d, 'sink.c')) or not shutil.which('ffmpeg') or not shutil.which('gcc'):
        print('sink: skipped (no apps checkout, ffmpeg or gcc)')
        return 0
    out = os.path.join(ROOT, 'build', 'host')
    os.makedirs(out, exist_ok=True)
    at = lambda n: os.path.join(out, n)
    exe = at('sink_host' + ('.exe' if os.name == 'nt' else ''))
    subprocess.run(['gcc', '-std=gnu11', '-O1', '-Wall', '-Wextra', '-Werror', '-I', d, '-o', exe, os.path.join(ROOT, 'tests', 'sink_host.c'),
                    os.path.join(d, 'sink.c'), os.path.join(d, 'sbcdec.c')], check=True)
    ff = ['ffmpeg', '-y', '-loglevel', 'error']
    bad = 0
    for rate, ch, kbit in ((44100, 2, 229), (48000, 2, 200), (44100, 1, 96)):
        n = rate
        pcm = [int(7000 * math.sin(6.28318 * (300 + 40 * c) * i / rate) + 4000 * math.sin(6.28318 * (2500 + 900 * c) * i / rate) * (i // 5000 % 2))
               for i in range(n) for c in range(ch)]
        open(at('sink.raw'), 'wb').write(struct.pack('<%dh' % len(pcm), *pcm))
        subprocess.run(ff + ['-f', 's16le', '-ar', str(rate), '-ac', str(ch), '-i', at('sink.raw'), '-c:a', 'sbc', '-b:a', '%dk' % kbit, at('sink.sbc')], check=True)
        subprocess.run(ff + ['-i', at('sink.sbc'), '-f', 's16le', at('sink_ref.raw')], check=True)
        r = subprocess.run([exe, at('sink.sbc'), at('sink_out.raw')], capture_output=True, text=True)
        print(r.stdout.strip())
        bad += r.returncode != 0
        ref = open(at('sink_ref.raw'), 'rb').read()
        ref = struct.unpack('<%dh' % (len(ref) // 2), ref)
        mono = [sum(ref[i:i + ch]) / ch for i in range(0, len(ref), ch)]
        got = open(at('sink_out.raw'), 'rb').read()
        got = struct.unpack('<%dh' % (len(got) // 2), got)
        m = min(len(mono), len(got))
        err = sum((mono[i] - got[i]) ** 2 for i in range(m)) or 1
        db = 10 * math.log10(sum(x * x for x in mono[:m]) / err)
        ok = db > 60 and m > n * 0.9
        bad += not ok
        print(('ok   ' if ok else 'FAIL ') + '%d Hz, %d channels: %.0f dB from ffmpeg' % (rate, ch, db))
    return bad != 0


if __name__ == '__main__':
    sys.exit(main())
