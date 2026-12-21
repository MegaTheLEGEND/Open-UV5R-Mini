#!/usr/bin/env python3
"""Long-running APRS FSK receiver profile experiment.

This drives the radio's cable monitor and compares what the UV-5R Mini decodes with a Graywolf KISS TNC
listening to the same channel. It needs:

  * firmware with the FSKRX_SetProfile API (the firmware built with the APRS profile settings);
  * the monitor-enabled APRS app (`build/apps/APRS-debug.bin`) installed and open in the FOREGROUND;
  * the radio on the cable at --port;
  * optionally a read-only Graywolf KISS TCP feed at --graywolf HOST:PORT.

The experiment alternates each candidate profile with the baseline it is testing:

    baseline, candidate A, baseline, candidate B, baseline, candidate C, ...

with the candidate order shuffled every cycle. Every '--slot-min' minutes it reads the exact counters over
`!app stat`, logs them, changes the profile with `!app prof BW GAIN FSK POST`, and logs `#aprs` events and
Graywolf KISS frames. Durations and counts are written as JSON lines, so a run can be stopped and reported on later.

    python3 tools/aprs_tune.py run --port /dev/ttyUSB2 --graywolf 192.168.1.6:8001 \\
        --slot-min 30 --hours 48
    python3 tools/aprs_tune.py report build/aprs_tune.jsonl

For a short 4-hour window, test the four highest-impact candidates with 15-minute slots
(two complete baseline-interleaved cycles):

    python3 tools/aprs_tune.py run --port /dev/ttyUSB2 --graywolf 192.168.1.6:8001 \\
        --candidates bw4,bw3,fsk96,post0 --slot-min 15 --hours 4

Stop the script with Ctrl-C; it restores the baseline profile before exiting.
"""
import argparse
import json
import os
import queue
import random
import socket
import statistics
import sys
import threading
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFAULT_LOG = os.path.join(ROOT, 'build', 'aprs_tune.jsonl')

BASELINE_NAME = 'baseline'
BASELINE = (1, 3, 0, 1)             # BW, RX gain, FSK gain, post-FM gain: the verified profile
CANDIDATES = (
    ('bw4',   (4, 3, 0, 1)),         # datasheet FFSK 1200/2400 bandwidth
    ('bw3',   (3, 3, 0, 1)),         # older upstream bandwidth
    ('fsk96', (1, 3, 96, 1)),        # TONE2/FSK gain 96 (and enable)
    ('post0', (1, 3, 0, 0)),         # 0 dB after FM demod instead of +6 dB
    ('gain2', (1, 2, 0, 1)),         # one step lower RX gain
)
PROFILES = {BASELINE_NAME: BASELINE}
PROFILES.update({name: params for name, params in CANDIDATES})


def stamp():
    t = time.time()
    return time.strftime('%H:%M:%S', time.localtime(t)) + '.%03d' % (int(t * 1000) % 1000)


class EventLog:
    def __init__(self, path):
        os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
        self.path = path
        self.f = open(path, 'a', encoding='utf-8', buffering=1)
        self.lock = threading.Lock()

    def write(self, kind, **fields):
        rec = {'t': round(time.time(), 3), 'time': time.strftime('%Y-%m-%dT%H:%M:%S'), 'type': kind}
        rec.update(fields)
        with self.lock:
            self.f.write(json.dumps(rec, separators=(',', ':')) + '\n')

    def close(self):
        with self.lock:
            self.f.close()


class RadioMonitor:
    """The radio's remote monitor over the KISS/programming cable (tools/radiomon.py protocol)."""

    def __init__(self, port, baud, log):
        self.port = port
        self.baud = baud
        self.log = log
        self.ser = None
        self.connected = threading.Event()
        self.replies = queue.Queue()
        self.lock = threading.Lock()
        self.stop = threading.Event()
        self.slot = -1
        self.last_connect_error = 0.0
        self.thread = threading.Thread(target=self._reader, daemon=True)
        self.thread.start()

    def _open(self):
        try:
            import serial
            self.ser = serial.serial_for_url(self.port, self.baud, timeout=0.2)
            self.connected.set()
            self.log.write('monitor_open', port=self.port)
            return True
        except Exception as e:
            now = time.time()
            if now - self.last_connect_error > 10:
                self.last_connect_error = now
                self.log.write('error', side='radio', error='open %s: %s' % (self.port, e))
            time.sleep(2)
            return False

    def _reader(self):
        buf = bytearray()
        while not self.stop.is_set():
            if self.ser is None:
                if not self._open():
                    continue
                buf.clear()
            try:
                data = self.ser.read(4096)
            except Exception as e:
                self.connected.clear()
                try:
                    self.ser.close()
                except Exception:
                    pass
                self.ser = None
                if self.stop.is_set():
                    break
                self.log.write('error', side='radio', error='read: %s' % e)
                time.sleep(1)
                continue
            if not data:
                continue
            buf.extend(data)
            while True:
                i = buf.find(b'\n')
                if i < 0:
                    break
                line = bytes(buf[:i]).rstrip(b'\r').decode('latin-1')
                del buf[:i + 1]
                self._line(line)
            if len(buf) > 8192:
                del buf[:-256]

    def _line(self, line):
        if line.startswith('#aprs '):
            self.log.write('aprs', source='uv', slot=self.slot, text=line[6:])
        elif line.startswith('@'):
            self.replies.put(line)

    def request(self, cmd, timeout=4.0):
        if not cmd.startswith('!'):
            cmd = '!' + cmd
        if not self.connected.wait(5.0):
            raise IOError('radio monitor not connected')
        with self.lock:
            while True:
                try:
                    self.replies.get_nowait()
                except queue.Empty:
                    break
            try:
                self.ser.write(b'\r\n' + cmd.encode('latin-1') + b'\r\n')
            except Exception as e:
                self.connected.clear()
                self.ser = None
                raise IOError('radio write: %s' % e)
            out = []
            end = time.time() + timeout
            while time.time() < end:
                try:
                    r = self.replies.get(timeout=min(0.1, max(0.01, end - time.time())))
                except queue.Empty:
                    continue
                out.append(r)
                if r == '@ok' or r.startswith('@err'):
                    return out
            raise TimeoutError('no reply to %s' % cmd)

    def profile(self):
        for line in self.request('app prof'):
            if line.startswith('@prof '):
                v = [int(x) for x in line.split()[1:]]
                if len(v) == 4:
                    return tuple(v)
        raise RuntimeError('app prof did not return @prof')

    def set_profile(self, params):
        if tuple(params) == BASELINE:
            name = BASELINE_NAME
        else:
            name = next((n for n, p in CANDIDATES if p == tuple(params)), '?')
        self.request('app prof %d %d %d %d' % tuple(params))
        got = self.profile()
        if got != tuple(params):
            raise RuntimeError('profile readback %s, wanted %s (%s)' % (got, params, name))

    def stats(self):
        for line in self.request('app stat'):
            if line.startswith('@syncs '):
                p = line.split()
                d = {}
                i = 0
                while i + 1 < len(p):
                    key = p[i].lstrip('@')
                    if key in ('syncs', 'done', 'words', 'frames', 'bad', 'mode', 'order'):
                        try:
                            d[key] = int(p[i + 1])
                        except ValueError:
                            pass
                    i += 2
                if all(k in d for k in ('syncs', 'done', 'words', 'frames', 'bad', 'mode', 'order')):
                    return d
        raise RuntimeError('app stat did not return @syncs')

    def close(self):
        self.stop.set()
        try:
            if self.ser is not None:
                self.ser.close()
        except Exception:
            pass
        self.thread.join(timeout=2.0)


def decode_ax25(raw):
    """Same TNC2-ish text as AX25_ToText() in src/radio/ax25.c (without FCS)."""
    if len(raw) < 14:
        return None

    def addr(b):
        if len(b) < 7:
            return None
        call = ''.join(chr((c >> 1) & 0x7f) for c in b[:6]).rstrip()
        if not call or any(c < ' ' or c > '~' for c in call):
            return None
        ssid = (b[6] >> 1) & 0x0f
        return call if ssid == 0 else '%s-%d' % (call, ssid)

    na = 0
    while (na + 1) * 7 <= len(raw):
        na += 1
        if raw[na * 7 - 1] & 1:
            break
    if na < 2 or na > 10 or not (raw[na * 7 - 1] & 1) or na * 7 + 1 > len(raw):
        return None
    dst = addr(raw[0:7])
    src = addr(raw[7:14])
    if not dst or not src:
        return None
    path = []
    last_h = -1
    for i in range(2, na):
        a = addr(raw[i * 7:(i + 1) * 7])
        if not a:
            return None
        path.append(a)
        if raw[i * 7 + 6] & 0x80:
            last_h = i
    text = '%s>%s' % (src, dst)
    for i, a in enumerate(path):
        text += ',' + a
        if i + 2 == last_h:
            text += '*'
    text += ':'
    off = na * 7
    if off >= len(raw):
        return None
    control = raw[off]
    off += 1
    if (control & 0xef) == 0x03 and off < len(raw):
        off += 1
    text += ''.join(chr(c) if 32 <= c < 127 else '.' for c in raw[off:])
    return text[:199]


class GraywolfKiss:
    """Read-only KISS feed from Graywolf. Never writes to the socket."""

    def __init__(self, host, port, log):
        self.host = host
        self.port = port
        self.log = log
        self.slot = -1
        self.stop = threading.Event()
        self.sock = None
        self.thread = threading.Thread(target=self._reader, daemon=True)
        self.thread.start()

    def _reader(self):
        while not self.stop.is_set():
            try:
                s = socket.create_connection((self.host, self.port), timeout=5)
                s.settimeout(0.5)
                self.sock = s
                self.log.write('graywolf_open', host=self.host, port=self.port)
                self._read(s)
            except Exception as e:
                if not self.stop.is_set():
                    self.log.write('error', side='graywolf', error=str(e))
                    time.sleep(2)
            finally:
                try:
                    if self.sock is not None:
                        self.sock.close()
                except Exception:
                    pass
                self.sock = None

    def _read(self, s):
        buf = bytearray()
        in_frame = False
        esc = False
        while not self.stop.is_set():
            try:
                data = s.recv(4096)
            except socket.timeout:
                continue
            if not data:
                raise ConnectionError('closed')
            for b in data:
                if b == 0xC0:
                    if in_frame and buf:
                        self._frame(bytes(buf))
                    buf.clear()
                    in_frame = True
                    esc = False
                elif not in_frame:
                    continue
                elif b == 0xDB:
                    esc = True
                elif esc:
                    if b == 0xDC:
                        buf.append(0xC0)
                    elif b == 0xDD:
                        buf.append(0xDB)
                    else:
                        buf.clear()
                        in_frame = False
                    esc = False
                else:
                    buf.append(b)

    def _frame(self, frame):
        if len(frame) < 2:
            return
        if (frame[0] & 0x0f) != 0:         # KISS command, not a data frame
            return
        text = decode_ax25(frame[1:])
        if text is not None:
            self.log.write('aprs', source='graywolf', slot=self.slot, text=text)

    def close(self):
        self.stop.set()
        try:
            if self.sock is not None:
                self.sock.close()
        except Exception:
            pass
        self.thread.join(timeout=2.0)


def build_slots(seed, candidates):
    rng = random.Random(seed)
    slot_id = 0
    cycle = 0
    while True:
        order = list(candidates)
        rng.shuffle(order)
        for name, params in order:
            base_id = slot_id
            yield {'slot': slot_id, 'cycle': cycle, 'role': 'base', 'profile': BASELINE_NAME,
                   'params': BASELINE, 'base_slot': None}
            slot_id += 1
            yield {'slot': slot_id, 'cycle': cycle, 'role': 'candidate', 'profile': name,
                   'params': params, 'base_slot': base_id}
            slot_id += 1
        cycle += 1


def write_slot_summary(log, cur, elapsed, totals, polls, errors, end_reason):
    log.write('slot_end', slot=cur['slot'], cycle=cur['cycle'], role=cur['role'], profile=cur['profile'],
              params=list(cur['params']), base_slot=cur['base_slot'], elapsed=round(elapsed, 3),
              totals=totals, polls=polls, errors=errors, reason=end_reason)
    hours = elapsed / 3600.0 if elapsed > 0 else 0.0
    def rate(k):
        return totals.get(k, 0) / hours if hours else 0.0
    print('%s slot %d %-8s %6.2fh  S=%d F=%d B=%d  F/h=%.1f  bad=%s' % (
        stamp(), cur['slot'], cur['profile'], hours, totals.get('syncs', 0), totals.get('frames', 0),
        totals.get('bad', 0), rate('frames'),
        ('%.1f%%' % (100.0 * totals.get('bad', 0) / (totals.get('frames', 0) + totals.get('bad', 0))))
        if totals.get('frames', 0) + totals.get('bad', 0) else '-'), flush=True)


def run(args):
    candidate_names = [n.strip() for n in args.candidates.split(',') if n.strip()]
    known = dict(CANDIDATES)
    unknown = [n for n in candidate_names if n not in known]
    if unknown or not candidate_names:
        raise SystemExit('unknown or empty --candidates: %s (known: %s)' % (
            ','.join(unknown) or '(empty)', ','.join(known)))
    candidates = [(n, known[n]) for n in candidate_names]
    profiles = {BASELINE_NAME: BASELINE}
    profiles.update({n: p for n, p in candidates})
    log = EventLog(args.out)
    seed = args.seed if args.seed is not None else int(time.time())
    log.write('session_start', seed=seed, port=args.port, graywolf=args.graywolf,
              slot_sec=args.slot_min * 60.0, hours=args.hours, profiles=profiles,
              baseline=list(BASELINE))
    radio = RadioMonitor(args.port, args.baud, log)
    gw = None
    if args.graywolf:
        host, _, port = args.graywolf.rpartition(':')
        if not host:
            host, port = args.graywolf, '8001'
        gw = GraywolfKiss(host, int(port), log)

    cur = None
    last_stats = None
    totals = {k: 0 for k in ('syncs', 'done', 'words', 'frames', 'bad')}
    polls = 0
    errors = 0
    cur_start = 0.0
    cur_end = 0.0
    params = None
    end_at = time.time() + args.hours * 3600.0 if args.hours > 0 else float('inf')
    slots = build_slots(seed, candidates)
    exit_reason = 'hours'

    def poll():
        nonlocal last_stats, polls, errors
        try:
            st = radio.stats()
        except Exception as e:
            errors += 1
            log.write('error', side='radio', error='poll: %s' % e)
            return None
        for k in totals:
            if last_stats is not None:
                d = (st[k] - last_stats[k]) & 0xffff
                if d > 0x8000:          # counter reset, not a wrap
                    d = st[k]
                totals[k] += d
        last_stats = st
        polls += 1
        log.write('stat', slot=cur['slot'] if cur else -1, stats=st)
        return st

    def start_slot(sl, start_time=None):
        nonlocal cur, totals, polls, errors, cur_start, cur_end, params, last_stats
        cur = sl
        radio.slot = sl['slot']
        if gw is not None:
            gw.slot = sl['slot']
        params = tuple(sl['params'])
        warned = False
        while not radio.stop.is_set():
            try:
                radio.set_profile(params)
                break
            except Exception as e:
                errors += 1
                log.write('error', side='radio', error='set profile %s: %s' % (params, e))
                if not warned:
                    print('%s waiting for the APRS debug app on %s (%s)' % (stamp(), args.port, e), flush=True)
                    warned = True
                time.sleep(2)
        cur_start = start_time if start_time is not None else time.time()
        cur_end = cur_start + args.slot_min * 60.0
        totals = {k: 0 for k in ('syncs', 'done', 'words', 'frames', 'bad')}
        polls = 0
        errors = 0
        last_stats = None
        try:
            poll()                     # seed the counter baseline after the profile change
        except Exception as e:
            log.write('error', side='radio', error='initial poll: %s' % e)
        log.write('slot_start', slot=sl['slot'], cycle=sl['cycle'], role=sl['role'], profile=sl['profile'],
                  params=list(params), base_slot=sl['base_slot'], start=round(cur_start, 3))
        print('%s slot %d/cycle %d %-8s %s  until %s' % (
            stamp(), sl['slot'], sl['cycle'], sl['profile'], params,
            time.strftime('%H:%M:%S', time.localtime(cur_end))), flush=True)

    try:
        start_slot(next(slots))
        next_poll = time.time() + args.poll
        while time.time() < end_at:
            now = time.time()
            if now >= cur_end:
                poll()
                elapsed = max(0.0, time.time() - cur_start)
                write_slot_summary(log, cur, elapsed, totals, polls, errors, 'complete')
                cur = None
                if time.time() >= end_at:
                    break
                start_slot(next(slots))
                next_poll = time.time() + args.poll
                continue
            if now >= next_poll:
                poll()
                next_poll = now + args.poll
            time.sleep(min(0.5, max(0.05, next_poll - time.time())))
        if cur is not None:
            poll()
            write_slot_summary(log, cur, max(0.0, time.time() - cur_start), totals, polls, errors, 'session_end')
            cur = None
    except KeyboardInterrupt:
        exit_reason = 'interrupted'
        if cur is not None:
            poll()
            write_slot_summary(log, cur, max(0.0, time.time() - cur_start), totals, polls, errors, 'interrupted')
            cur = None
    finally:
        try:
            radio.set_profile(BASELINE)
        except Exception as e:
            log.write('error', side='radio', error='restore baseline: %s' % e)
        log.write('session_end', reason=exit_reason)
        radio.close()
        if gw is not None:
            gw.close()
        log.close()
    print_report(args.out)


def load_records(path):
    recs = []
    with open(path, encoding='utf-8') as f:
        for line in f:
            line = line.strip()
            if not line:
                continue
            try:
                recs.append(json.loads(line))
            except ValueError:
                pass
    return recs


def match_events(recs, tolerance=5.0):
    rows = [(r['t'], r.get('source'), r.get('text', ''), r.get('slot', -1)) for r in recs
            if r.get('type') == 'aprs' and 'text' in r]
    uv = sorted([r for r in rows if r[1] == 'uv'], key=lambda x: x[0])
    gw = sorted([r for r in rows if r[1] == 'graywolf'], key=lambda x: x[0])
    uv_matched = {}
    gw_matched = {}
    used = [False] * len(gw)
    j0 = 0
    for t, _, text, slot in uv:
        while j0 < len(gw) and gw[j0][0] < t - tolerance:
            j0 += 1
        for j in range(j0, len(gw)):
            gt, _, gtext, gslot = gw[j]
            if gt > t + tolerance:
                break
            if not used[j] and gtext == text:
                used[j] = True
                uv_matched[slot] = uv_matched.get(slot, 0) + 1
                gw_matched[gslot] = gw_matched.get(gslot, 0) + 1
                break
    uv_by_slot = {}
    gw_by_slot = {}
    for _, src, _, slot in rows:
        if src == 'uv':
            uv_by_slot[slot] = uv_by_slot.get(slot, 0) + 1
        elif src == 'graywolf':
            gw_by_slot[slot] = gw_by_slot.get(slot, 0) + 1
    return uv_by_slot, gw_by_slot, uv_matched, gw_matched


def print_report(path):
    recs = load_records(path)
    ends = [r for r in recs if r.get('type') == 'slot_end']
    if not ends:
        print('No completed slots in %s' % path)
        return
    uv_by_slot, gw_by_slot, uv_matched, gw_matched = match_events(recs)
    by_id = {r['slot']: r for r in ends}
    groups = {}
    for r in ends:
        groups.setdefault(r.get('profile', '?'), []).append(r)

    print('\nCompleted %d slots in %s' % (len(ends), path))
    print('%-9s %5s %7s %8s %8s %7s %7s %9s %7s %8s %8s' % (
        'profile', 'slots', 'hours', 'F/h', 'S/h', 'F/S%', 'bad%', 'UV events', 'GW/h', 'matched%', 'match/h'))
    for name in [BASELINE_NAME] + [n for n, _ in CANDIDATES]:
        rs = groups.get(name)
        if not rs:
            continue
        hours = sum(r.get('elapsed', 0) for r in rs) / 3600.0
        sums = {k: sum(r.get('totals', {}).get(k, 0) for r in rs) for k in ('syncs', 'frames', 'bad')}
        uv_n = sum(uv_by_slot.get(r['slot'], 0) for r in rs)
        gw_n = sum(gw_by_slot.get(r['slot'], 0) for r in rs)
        mt_n = sum(uv_matched.get(r['slot'], 0) for r in rs)
        f = sums['frames']
        s = sums['syncs']
        b = sums['bad']
        print('%-9s %5d %7.2f %8.1f %8.1f %7s %7s %9.1f %7s %8s %8.1f' % (
            name, len(rs), hours,
            f / hours if hours else 0, s / hours if hours else 0,
            ('%.1f' % (100.0 * f / s)) if s else '-',
            ('%.1f' % (100.0 * b / (f + b))) if f + b else '-',
            uv_n / hours if hours else 0,
            ('%.1f' % (gw_n / hours)) if hours and gw_n else '-',
            ('%.1f' % (100.0 * mt_n / gw_n)) if gw_n else '-',
            mt_n / hours if hours else 0))

    # Paired comparison with the baseline slot immediately before each candidate.
    print('\nPaired against the preceding baseline slot (ratios; mean / median):')
    print('%-9s %5s %10s %10s %10s %10s %10s' % (
        'profile', 'pairs', 'F/h', 'F/S', 'matched/h', 'GW/h', 'matched'))
    for name, _ in CANDIDATES:
        vals = {k: [] for k in ('f_h', 'f_s', 'm_h', 'gw_h', 'm')}
        pair_count = 0
        for r in groups.get(name, []):
            base = by_id.get(r.get('base_slot'))
            if not base:
                continue
            pair_count += 1
            bh = base.get('elapsed', 0) / 3600.0
            ch = r.get('elapsed', 0) / 3600.0
            if not bh or not ch:
                continue
            bt = base.get('totals', {})
            ct = r.get('totals', {})
            bgw = gw_by_slot.get(base['slot'], 0) / bh
            cgw = gw_by_slot.get(r['slot'], 0) / ch
            bm = uv_matched.get(base['slot'], 0) / bh
            cm = uv_matched.get(r['slot'], 0) / ch
            if bt.get('frames', 0) / bh > 0:
                vals['f_h'].append((ct.get('frames', 0) / ch) / (bt.get('frames', 0) / bh))
            if bt.get('syncs', 0) and ct.get('syncs', 0) and bt.get('frames', 0) and ct.get('frames', 0):
                vals['f_s'].append((ct['frames'] / ct['syncs']) / (bt['frames'] / bt['syncs']))
            if bm > 0:
                vals['m_h'].append(cm / bm)
            if bgw > 0:
                vals['gw_h'].append(cgw / bgw)
            b_rate = uv_matched.get(base['slot'], 0) / gw_by_slot.get(base['slot'], 0) if gw_by_slot.get(base['slot'], 0) else 0
            c_rate = uv_matched.get(r['slot'], 0) / gw_by_slot.get(r['slot'], 0) if gw_by_slot.get(r['slot'], 0) else 0
            if b_rate > 0:
                vals['m'].append(c_rate / b_rate)
        def fmt(v):
            if not v:
                return '-'
            return '%.2f/%.2f' % (statistics.mean(v), statistics.median(v))
        print('%-9s %5d %10s %10s %10s %10s %10s' % (
            name, pair_count, fmt(vals['f_h']), fmt(vals['f_s']), fmt(vals['m_h']),
            fmt(vals['gw_h']), fmt(vals['m'])))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='what', required=True)
    r = sub.add_parser('run', help='run the profile schedule')
    r.add_argument('--port', required=True, help='radio cable port (e.g. /dev/ttyUSB2)')
    r.add_argument('--baud', type=int, default=115200)
    r.add_argument('--graywolf', default='192.168.1.6:8001', help='Graywolf KISS TCP feed (HOST:PORT); empty disables it')
    r.add_argument('--slot-min', type=float, default=30.0, help='minutes per profile slot')
    r.add_argument('--candidates', default=','.join(n for n, _ in CANDIDATES),
                   help='comma-separated candidate names (default: all)')
    r.add_argument('--hours', type=float, default=48.0, help='total run hours (0 = forever)')
    r.add_argument('--poll', type=float, default=15.0, help='seconds between stat polls')
    r.add_argument('--out', default=DEFAULT_LOG, help='JSONL log file')
    r.add_argument('--seed', type=int, default=None, help='shuffle seed (default: start time)')
    r.set_defaults(func=run)
    rp = sub.add_parser('report', help='summarise a run log')
    rp.add_argument('path', nargs='?', default=DEFAULT_LOG)
    rp.set_defaults(func=lambda a: print_report(a.path))
    a = ap.parse_args()
    return a.func(a)


if __name__ == '__main__':
    sys.exit(main())
