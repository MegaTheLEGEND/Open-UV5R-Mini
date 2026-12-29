"""The wire check that every receiver app opens with (src/app/rxinput.c), against a made-up sampler and radio chip: python tests/rxinput_host.py"""
import os, subprocess, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'build', 'host')
os.makedirs(OUT, exist_ok=True)
exe = os.path.join(OUT, 'rxinput_host.exe' if os.name == 'nt' else 'rxinput_host')
r = subprocess.run(['gcc', '-std=gnu11', '-O1', '-Wall', '-Wextra', '-DAPP_FM_ENABLE=1', '-I', os.path.join(ROOT, 'src'),
                    os.path.join(ROOT, 'tests', 'rxinput_host.c'), os.path.join(ROOT, 'src', 'app', 'rxinput.c'), '-o', exe, '-lm'])
if r.returncode or subprocess.run([exe]).returncode:
    sys.exit(1)
# Listen (src/app/audiolink.c): which input it takes, and that it looks for the wire first, with a station on too
exe = os.path.join(OUT, 'listen_host.exe' if os.name == 'nt' else 'listen_host')
r = subprocess.run(['gcc', '-std=gnu11', '-O1', '-Wall', '-Wextra', '-I', os.path.join(ROOT, 'src'), os.path.join(ROOT, 'tests', 'listen_host.c'),
                    os.path.join(ROOT, 'src', 'app', 'audiolink.c'), '-o', exe])
if r.returncode or subprocess.run([exe]).returncode:
    sys.exit(1)
# the FM radio's sound to the phone
exe = os.path.join(OUT, 'listenfm_host.exe' if os.name == 'nt' else 'listenfm_host')
r = subprocess.run(['gcc', '-std=gnu11', '-O1', '-Wall', '-Wextra', '-I', os.path.join(ROOT, 'src'), os.path.join(ROOT, 'tests', 'listenfm_host.c'),
                    os.path.join(ROOT, 'src', 'app', 'audiolink.c'), '-o', exe, '-lm'])
sys.exit(r.returncode or subprocess.run([exe]).returncode)
