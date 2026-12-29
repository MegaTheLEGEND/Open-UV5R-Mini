#!/usr/bin/env python3
"""tools/radiomon.py against a made-up serial port that stops passing bytes until it is opened again: a write that fails, a write
that never comes back (the Prolific driver ignores the time-out), and a radio that is not
heard. Both come back by themselves.   python tests/radiomon_host.py"""
import os, sys, tempfile, threading, time, types
sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'tools'))
import radiomon

class SerialException(IOError): pass
class Port:
    opens, stuck = 0, None                    # stuck: this port neither takes nor gives; 'write' or 'read'
    def __init__(self, write_timeout):
        Port.opens += 1; Port.stuck = None; self.ended = threading.Event(); self.out = b''; self.wt = write_timeout
    def write(self, b):
        if Port.stuck == 'write':
            assert self.wt, 'a write without a time-out never comes back'
            raise SerialException('Write timeout')
        if Port.stuck == 'forever': assert self.ended.wait(5), 'nobody ended the write'; return
        if Port.stuck is None and b'!ping' in b: self.out += b'@pong x\r\n@ok\r\n'
    def read(self, n):
        time.sleep(.005); b, self.out = self.out, b''; return b
    def cancel_write(self): self.ended.set()
    def close(self): pass
sys.modules['serial'] = types.SimpleNamespace(SerialException=SerialException, serial_for_url=lambda port, baud, timeout, write_timeout=None: Port(write_timeout))
d = tempfile.mkdtemp(); radiomon.LOG = os.path.join(d, 'log'); radiomon.STUCK = .3
r = radiomon.Radio('X', 115200); time.sleep(.1)
assert r.command('ping', 1)[-1] == '@ok' and Port.opens == 1
for how in ('write', 'read', 'forever'):
    n = Port.opens; Port.stuck = how; tries = 0
    while r.command('ping', .3)[-1] != '@ok':
        tries += 1; assert tries < 5, how; time.sleep(.1)
    assert Port.opens == n + 1, how
    print('ok    the port stops (%s): back after %d commands' % (how, tries))
r.ser.out = b'\x00\xf8@up go\r\n\x00'; time.sleep(.1); t = time.time(); assert r.command('ping', 1)[-1] == '@ok' and time.time() - t < .9; print('ok    a stray byte before an answer')
for _ in range(5): assert r.command('ping', 1)[-1] == '@ok'
assert Port.opens == 4; print('radiomon_host: all passed')
