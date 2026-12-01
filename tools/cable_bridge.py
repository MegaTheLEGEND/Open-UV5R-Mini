#!/usr/bin/env python3
r"""The radio's cable on another computer, over the home network: the radio by a window, the tools where they are.

Where the radio is (Linux: no extra packages; else pyserial):

    python3 cable_bridge.py serve --key-file bridge.key --allow 192.0.2.10     # --allow: the only address let in

Where the tools are:

    python tools/cable_bridge.py key build/private/bridge.key                  # once: makes the key, for both ends
    python tools/cable_bridge.py connect 192.0.2.20 --key-file build/private/bridge.key
    python tools/radiomon.py serve --port socket://localhost:5006              # and any other tool of ours

Both ends must have the same key: each proves it to the other, and every piece of data is marked with it, so nobody else
on the network can send the radio anything (what goes over is not secret, though). Who can use the port at localhost:5006
has the cable. Nothing here knows what the bytes mean; a full cable update has not been tried over it, use the cable itself.
"""
import argparse
import glob
import hashlib
import hmac
import os
import secrets
import socket
import struct
import sys
import threading
import time

PORT, LOCAL = 5007, 5006
BAUD = 115200
MAGIC = b'UV5RBR1\n'
IDLE = 15                                # seconds without anything: the link is gone (a ping goes every 5)


def mac(key, *parts):
    return hmac.new(key, b''.join(parts), hashlib.sha256).digest()


def read_key(a):
    k = open(a.key_file).read().strip().upper().replace('-', '') if a.key_file else (a.key or '').upper().replace('-', '')
    if len(k) < 16:
        sys.exit('no key, or a short one (16 letters or more)')
    return hashlib.sha256(b'uv5r cable bridge ' + k.encode()).digest()


def exactly(s, n):
    b = b''
    while len(b) < n:
        c = s.recv(n - len(b))
        if not c:
            raise OSError('closed')
        b += c
    return b


class Link:
    """a connection whose other end has shown that it has the key; frames: length, data, mark"""

    def __init__(self, s, key, server):
        self.s, self.lock = s, threading.Lock()
        s.settimeout(IDLE)
        if s.family in (socket.AF_INET, socket.AF_INET6):
            s.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        mine = secrets.token_bytes(32)
        s.sendall(MAGIC + mine)
        if exactly(s, len(MAGIC)) != MAGIC:
            raise OSError('not a cable bridge')
        its = exactly(s, 32)
        if hmac.compare_digest(mine, its):
            raise OSError('an echo')
        a, b = (its, mine) if server else (mine, its)        # the one who called, then the one called
        me, it = (b'S', b'C') if server else (b'C', b'S')
        s.sendall(mac(key, b'hello', me, a, b))
        if not hmac.compare_digest(exactly(s, 32), mac(key, b'hello', it, a, b)):
            raise OSError('another key')
        self.out, self.inn = mac(key, b'data', me, a, b), mac(key, b'data', it, a, b)
        self.n_out = self.n_in = 0

    def send(self, data):
        with self.lock:
            h = struct.pack('>H', len(data))
            m = mac(self.out, struct.pack('>Q', self.n_out), h, data)[:16]
            self.n_out += 1
            self.s.sendall(h + data + m)

    def recv(self):
        h = exactly(self.s, 2)
        d = exactly(self.s, struct.unpack('>H', h)[0])
        if not hmac.compare_digest(exactly(self.s, 16), mac(self.inn, struct.pack('>Q', self.n_in), h, d)[:16]):
            raise OSError('changed on the way')
        self.n_in += 1
        return d

    def pings(self, alive):
        while alive():
            time.sleep(5)
            try:
                self.send(b'')
            except OSError:
                return


class Tty:
    """the serial port with Linux's own means"""

    def __init__(self, path):
        import termios
        self.fd = os.open(path, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        t = termios.tcgetattr(self.fd)
        speed = getattr(termios, 'B%d' % BAUD)
        cc = t[6]
        cc[termios.VMIN], cc[termios.VTIME] = 0, 0
        termios.tcsetattr(self.fd, termios.TCSANOW,
                          [0, 0, termios.CS8 | termios.CREAD | termios.CLOCAL, 0, speed, speed, cc])
        termios.tcflush(self.fd, termios.TCIOFLUSH)

    def read(self):
        import select
        if not select.select([self.fd], [], [], 0.1)[0]:
            return b''
        b = os.read(self.fd, 4096)
        if not b:
            raise OSError('unplugged')
        return b

    def write(self, b):
        import select
        while b:
            if not select.select([], [self.fd], [], 5)[1]:
                raise OSError('the port takes nothing')
            b = b[os.write(self.fd, b):]

    def close(self):
        os.close(self.fd)


class PySerial:
    def __init__(self, path):
        import serial
        self.s = serial.serial_for_url(path, BAUD, timeout=0.02)

    def read(self):
        return self.s.read(4096)

    def write(self, b):
        self.s.write(b)

    def close(self):
        self.s.close()


def find_port():
    for g in ('/dev/serial/by-id/*', '/dev/ttyUSB*', '/dev/ttyACM*'):
        f = sorted(glob.glob(g))
        if len(f) > 1:
            print('more than one: ' + ', '.join(f) + '; taking the first, --port for another', flush=True)
        if f:
            return f[0]
    raise OSError('no serial port: is the cable in?')


def open_port(a):
    p = a.port or find_port()
    return (Tty if p.startswith('/dev/') else PySerial)(p), p


def serve_one(s, key, a):
    link = Link(s, key, True)
    port, name = open_port(a)
    up = [True]
    print('linked, %s' % name, flush=True)

    def from_radio():
        try:
            while up[0]:
                b = port.read()
                if b:
                    link.send(b)
        except Exception as e:               # whatever the port says: the link goes, and all is opened anew
            print('port: %s' % e, flush=True)
        up[0] = False
        try:
            s.shutdown(socket.SHUT_RDWR)
        except OSError:
            pass
    t = threading.Thread(target=from_radio, daemon=True)
    t.start()
    threading.Thread(target=link.pings, args=(lambda: up[0],), daemon=True).start()
    try:
        while up[0]:
            b = link.recv()
            if b:
                port.write(b)
    finally:
        up[0] = False
        t.join(3)
        port.close()


def serve(a):
    key = read_key(a)
    try:
        port, name = open_port(a)
        port.close()
        print('cable: %s' % name, flush=True)
    except PermissionError as e:
        sys.exit('%s\nsudo usermod -aG dialout $USER   then log out and in' % e)
    except OSError as e:
        print('%s (it is looked for again later)' % e, flush=True)
    l = socket.socket()
    l.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    l.bind((a.bind, a.tcp))
    l.listen(1)
    print('waiting on port %d, for %s only' % (a.tcp, a.allow), flush=True)
    while True:
        s, who = l.accept()
        with s:
            if who[0] != a.allow:
                print('refused: %s' % who[0], flush=True)
                continue
            try:
                serve_one(s, key, a)
            except Exception as e:
                print('%s' % e, flush=True)
        print('waiting', flush=True)


def connect(a):
    key = read_key(a)
    l = socket.socket()
    if os.name == 'nt':
        l.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE, 1)
    else:
        l.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    l.bind(('127.0.0.1', a.local))
    l.listen(1)
    print('socket://localhost:%d' % a.local, flush=True)
    while True:
        c, _ = l.accept()
        c.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        try:
            s = socket.create_connection((a.host, a.tcp), timeout=8)
            link = Link(s, key, False)
        except OSError as e:
            print('%s: %s' % (a.host, e), flush=True)
            c.close()
            continue
        print('linked', flush=True)
        up = [True]

        def down(s=s, c=c, up=up):
            up[0] = False
            for x in (s, c):
                try:
                    x.shutdown(socket.SHUT_RDWR)
                except OSError:
                    pass

        def from_tool(link=link, c=c, down=down):
            try:
                while True:
                    b = c.recv(4096)
                    if not b:
                        break
                    link.send(b)
            except OSError:
                pass
            down()
        t = threading.Thread(target=from_tool, daemon=True)
        t.start()
        threading.Thread(target=link.pings, args=(lambda up=up: up[0],), daemon=True).start()
        try:
            while up[0]:
                b = link.recv()
                if b:
                    c.sendall(b)
        except OSError as e:
            if up[0]:
                print('%s' % e, flush=True)
        down()
        t.join(3)
        c.close()
        s.close()
        print('closed', flush=True)


def make_key(a):
    if os.path.exists(a.file):
        sys.exit('%s is there already' % a.file)
    k = ''.join(secrets.choice('ABCDEFGHJKMNPQRSTVWXYZ23456789') for _ in range(20))
    with open(a.file, 'w', newline='\n') as f:
        f.write('-'.join(k[i:i + 5] for i in range(0, 20, 5)) + '\n')
    print('in %s' % a.file)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='what', required=True)
    p = sub.add_parser('serve')
    p.add_argument('--port', help='the serial port (found by itself on Linux)')
    p.add_argument('--allow', required=True, help='the address of the computer with the tools')
    p.add_argument('--bind', default='0.0.0.0')
    p.set_defaults(f=serve)
    q = sub.add_parser('connect')
    q.add_argument('host')
    q.add_argument('--local', type=int, default=LOCAL)
    q.set_defaults(f=connect)
    for x in (p, q):
        x.add_argument('--tcp', type=int, default=PORT)
        x.add_argument('--key')
        x.add_argument('--key-file')
    k = sub.add_parser('key')
    k.add_argument('file')
    k.set_defaults(f=make_key)
    a = ap.parse_args()
    try:
        a.f(a)
    except KeyboardInterrupt:
        pass


if __name__ == '__main__':
    main()
