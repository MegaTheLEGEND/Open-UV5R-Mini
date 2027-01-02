"""Host-side serial timing and framing. No serial adapter or firmware files needed."""
import struct
import sys
import unittest
from pathlib import Path
from unittest.mock import Mock, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import uv5r_flasher as F  # noqa: E402


class Port:
    # Setting timeout again on an open pySerial port calls SetCommState on Windows.
    def __init__(self, port, baudrate, timeout):
        assert baudrate == 9600 and timeout == 0
        self.queue = []
        self.reads = 0

    @property
    def timeout(self):
        return 0

    def read(self, n):
        self.reads += 1
        return self.queue.pop(0) if self.queue else b''


class SerialTests(unittest.TestCase):
    def setUp(self):
        with patch.dict(sys.modules, serial=Mock(serial_for_url=Port)):
            self.link = F.SerialLink('fake')

    def test_poll_once_even_when_empty(self):
        self.assertEqual(self.link.read(0), b'')
        self.link.s.queue.append(b'abc')
        self.assertEqual(self.link.read(0), b'abc')
        self.assertEqual(self.link.s.reads, 2)

    def test_deadline_and_first_bytes(self):
        now = [0.0]

        def advance(seconds):
            self.assertTrue(0 < seconds <= 0.001)
            now[0] += seconds

        with patch.object(F.time, 'monotonic', lambda: now[0]), patch.object(F.time, 'sleep', advance):
            self.assertEqual(self.link.read(0.0025), b'')
            self.assertAlmostEqual(now[0], 0.0025)
            self.link.s.queue.extend([b'', b'first', b'second'])
            self.assertEqual(self.link.read(0.25), b'first')
            self.assertAlmostEqual(now[0], 0.0035)
            self.assertEqual(self.link.read(0), b'second')

    def test_damaged_length_then_split_request(self):
        req = struct.pack('<II', 0x4b600, 512)
        packet = F.frame(F.CMD_DATA, req)
        parser = F.FrameParser(max_length=0x100)
        bad = bytearray(packet)
        bad[3] = 2  # 0x0209 instead of 0x0009, reported in #85
        self.assertEqual(parser.feed(bad + packet[:3]), [(None, b'')])
        self.assertEqual(parser.feed(packet[3:]), [(F.CMD_DATA, req)])
        reply = req + bytes(512)
        self.assertEqual(F.FrameParser().feed(F.frame(F.CMD_DATA, reply)), [(F.CMD_DATA, reply)])

    def test_reask_then_next_request(self):
        """Issue 118: a re-ask of a block just answered, the next request in a later read. Old data must not go out."""
        def ask(off):
            return F.frame(F.CMD_DATA, struct.pack('<II', off, 512))
        a, b = 0x7000, 0x6E00
        done = F.frame(F.CMD_RESULT, b'\0')
        # after each answer: (seconds later, bytes) as the loader sends them
        for after_a, want in (([(0, ask(a)), (0.03, ask(b))], [a, b]),          # it had the block
                              ([(0, ask(a)[:7]), (0.01, ask(a)[7:] + ask(b)[:5]), (0.03, ask(b)[5:])], [a, b]),
                              ([(0, ask(a))], [a, a, b])):                      # really lost: answered again
            sent, line = [], [(0, F.frame(F.CMD_BAUD))]
            scripts = [after_a, [(0, ask(b))], [(0, done)]] if want == [a, a, b] else [after_a, [(0, done)]]

            class Link:
                def read(self, timeout):
                    end = F.time.monotonic() + timeout
                    while True:
                        if line and line[0][0] <= F.time.monotonic():
                            return line.pop(0)[1]
                        if F.time.monotonic() >= end:
                            return b''
                        F.time.sleep(0.001)

                def write(self, data):
                    if len(data) > 512:
                        F.time.sleep(F.DUP_WINDOW + 0.02)   # an answer takes 0.55 s on the wire
                    now = F.time.monotonic()
                    for cmd, d in F.FrameParser().feed(data):
                        if cmd == F.CMD_BAUD:
                            line.append((now, F.frame(F.CMD_LENGTH, struct.pack('<I', 0x78000))))
                        elif cmd == F.CMD_LENGTH:
                            line.append((now, ask(a)))
                        elif cmd == F.CMD_DATA:
                            sent.append(struct.unpack_from('<I', d)[0])
                            line.extend((now + t, x) for t, x in scripts.pop(0))

            with patch.object(F, 'ufw_files', lambda u: (None, {'flash.bin': (0x200, 0x7B000, 0)})), \
                    patch.object(F, 'LOADER_BAUD', 9600):
                ok, _ = F.flash_radio(Link(), bytes(0x80000), lambda s: None, resume_only=True)
            self.assertTrue(ok)
            self.assertEqual(sent, want)


if __name__ == '__main__':
    unittest.main()
