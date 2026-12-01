#!/usr/bin/env python3
"""tools/cable_bridge.py: both ends on this computer, a pretend radio behind a socket (and, on Linux, behind a pty)."""
import os, socket, subprocess, sys, tempfile, threading, time
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TOOL = os.path.join(ROOT, 'tools', 'cable_bridge.py')
bad = 0


def check(ok, what):
    global bad
    bad += not ok
    print(('ok    ' if ok else 'FAIL  ') + what, flush=True)


def free():
    s = socket.socket()
    s.bind(('127.0.0.1', 0))
    p = s.getsockname()[1]
    s.close()
    return p


def radio_socket():                      # answers what it gets, upside down in case
    l = socket.socket()
    l.bind(('127.0.0.1', 0))
    l.listen(4)

    def run():
        while True:
            c, _ = l.accept()
            threading.Thread(target=one, args=(c,), daemon=True).start()

    def one(c):
        try:
            while True:
                b = c.recv(4096)
                if not b:
                    return
                c.sendall(bytes(x ^ 0x20 for x in b))
        except OSError:
            pass
    threading.Thread(target=run, daemon=True).start()
    return 'socket://127.0.0.1:%d' % l.getsockname()[1]


def radio_pty():
    import pty, tty
    m, s = pty.openpty()
    tty.setraw(s)

    def run():
        while True:
            b = os.read(m, 4096)
            os.write(m, bytes(x ^ 0x20 for x in b))
    threading.Thread(target=run, daemon=True).start()
    return os.ttyname(s)


procs = []


def start(*a):
    p = subprocess.Popen([sys.executable, TOOL, *a], stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    procs.append(p)
    p.lines = []
    threading.Thread(target=lambda: [p.lines.append(x.strip()) for x in p.stdout], daemon=True).start()
    return p


def said(p, t, s=6):
    e = time.time() + s
    while time.time() < e:
        if any(t in x for x in p.lines):
            return True
        time.sleep(.05)
    return False


def talk(port, data, t=10):
    got = b''
    try:
        with socket.create_connection(('127.0.0.1', port), timeout=t) as s:
            threading.Thread(target=lambda: s.sendall(data), daemon=True).start()
            while len(got) < len(data):
                b = s.recv(4096)
                if not b:
                    break
                got += b
    except OSError:
        pass
    return got


d = tempfile.mkdtemp()
kf, kf2 = os.path.join(d, 'k'), os.path.join(d, 'k2')
for k in (kf, kf2):
    subprocess.run([sys.executable, TOOL, 'key', k], check=True, stdout=subprocess.DEVNULL)
check(subprocess.run([sys.executable, TOOL, 'key', kf], capture_output=True).returncode != 0, 'a key is never replaced')
data = bytes(range(256)) * 40
want = bytes(x ^ 0x20 for x in data)
for name, radio in [('socket', radio_socket)] + ([('pty', radio_pty)] if os.name == 'posix' else []):
    tcp, loc, loc2 = free(), free(), free()
    sv = start('serve', '--port', radio(), '--allow', '127.0.0.1', '--bind', '127.0.0.1', '--tcp', str(tcp), '--key-file', kf)
    check(said(sv, 'waiting on'), name + ': serving')
    cl = start('connect', '127.0.0.1', '--tcp', str(tcp), '--local', str(loc), '--key-file', kf)
    said(cl, 'socket://')
    check(talk(loc, data) == want, name + ': 10 KB there and back, every byte value')
    time.sleep(.5)
    check(talk(loc, b'again') == bytes(x ^ 0x20 for x in b'again'), name + ': a second time')
    no = start('connect', '127.0.0.1', '--tcp', str(tcp), '--local', str(loc2), '--key-file', kf2)
    said(no, 'socket://')
    time.sleep(.5)
    check(talk(loc2, b'x') == b'' and said(sv, 'another key'), name + ': another key gets nothing')
    with socket.create_connection(('127.0.0.1', tcp)) as s:      # no key at all
        s.sendall(b'!up info\r\n' * 20)
        s.settimeout(4)
        got = b''
        try:
            while True:
                b = s.recv(4096)
                if not b:
                    break
                got += b
        except OSError:
            pass
    check(len(got) <= 8 + 32 + 32, name + ': a stranger gets only the hello')
    check(talk(loc, b'still') == bytes(x ^ 0x20 for x in b'still'), name + ': and it goes on')
    sv.kill()
    time.sleep(.3)
    check(talk(loc, b'x', 12) == b'', name + ': the other computer gone: closed')
tcp = free()
sv = start('serve', '--port', radio_socket(), '--allow', '192.0.2.1', '--bind', '127.0.0.1', '--tcp', str(tcp), '--key-file', kf)
said(sv, 'waiting on')
loc = free()
cl = start('connect', '127.0.0.1', '--tcp', str(tcp), '--local', str(loc), '--key-file', kf)
said(cl, 'socket://')
check(talk(loc, b'x') == b'' and said(sv, 'refused'), 'another address is refused')
# changed on the way
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import cable_bridge as cb
a, b = socket.socketpair()
r = {}
t = threading.Thread(target=lambda: r.update(x=cb.Link(b, b'k' * 32, True)))
t.start()
c = cb.Link(a, b'k' * 32, False)
t.join()
orig = a.sendall
sent = []


class Bend:
    def sendall(self, x):
        orig(x[:3] + bytes([x[3] ^ 1]) + x[4:])


c.send(b'good')
check(r['x'].recv() == b'good', 'a frame')
c.s = Bend()
c.send(b'good')
try:
    r['x'].recv()
    check(False, 'a changed frame: taken')
except OSError as e:
    check('changed' in str(e), 'a changed frame is refused')
for p in procs:
    p.kill()
print('cable_bridge_host: ' + ('%d FAILED' % bad if bad else 'all passed'), flush=True)
os._exit(1 if bad else 0)
