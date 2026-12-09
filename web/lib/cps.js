// A codeplug: the radio's channels, VFOs, settings, DTMF and ANI as its external flash keeps them, plus the cable
// session that reads and writes them (src/app/program.c). Pure data, no DOM, so Node can test it (tests/cps_host.mjs).
//
// Where each layout comes from:
//   channels  src/store/channels.h (32 bytes a slot, 999 slots from 0x0000)
//   tones     src/radio/tones.h and tones.c (u16: 0 none, 1..105 DCS, 106..210 DCS inverted, >=600 CTCSS in 0.1 Hz)
//   VFO       src/store/settings.h and settings.c (0x8000, 64 bytes: A, B)
//   settings  src/store/settings.h and the SET_ITEMS table in src/app/app.c (0x9000, 64 bytes)
//   DTMF/ANI  src/store/settings.h and src/radio/dtmfseq.h (0xA000, 0xA180, 0xA190)
//
// What is never written: anything above 0xA1BF. Calibration sits at 0xF000 (AGENTS.md rule 6).

export const PROG_BAUD = 115200;
export const HELLO_TEXT = 'PROGRAMCOLORPROU';
export const BLOCK = 64;
export const CHANNEL_COUNT = 999;
export const CHANNEL_SIZE = 32;

// The four areas the page may write. 0x7D00 covers the 999 records (0x7CE0) in whole 64-byte blocks and stops
// before the VFO block at 0x8000.
export const AREAS = {
  channels: { addr: 0x0000, len: 0x7D00, name: 'Channels' },
  vfo: { addr: 0x8000, len: 64, name: 'VFO' },
  settings: { addr: 0x9000, len: 64, name: 'Settings' },
  dtmf: { addr: 0xA000, len: 0x1C0, name: 'DTMF' },
};

// The radio's own limits (src/radio/radio.h): receive 18-1300 MHz, no 660-840 MHz; a record holds 8 BCD digits.
export const FREQ_MIN = 1800000;
export const FREQ_MAX = 130000000;
export const FREQ_GAP_LO = 66000000;
export const FREQ_GAP_HI = 84000000;
export const FREQ_SAVED_MAX = 99999999;
// Amateur bands this radio transmits in (src/radio/txlock.h, the widest regions).
export const HAM_BANDS = [[14400000, 14800000], [42000000, 45000000]];

export const STEPS = [250, 500, 625, 1000, 1250, 2000, 2500, 5000, 10000];   // src/radio/radio.c RADIO_Steps
export const MODULATION = ['Auto', 'FM', 'AM', 'USB'];
export const PTT_ID = ['Off', 'At start', 'At end', 'Both'];

/* ---------------------------------------------------------------------------------------------- bytes */

export function u16(b, at) { return b[at] | (b[at + 1] << 8); }
export function put16(b, at, v) { b[at] = v & 0xFF; b[at + 1] = (v >> 8) & 0xFF; }

export function bcdFreq(b, at = 0) {          // -1 when a nibble is not a digit
  let v = 0;
  for (let i = 3; i >= 0; i--) {
    const hi = b[at + i] >> 4, lo = b[at + i] & 15;
    if (hi > 9 || lo > 9) return -1;
    v = v * 100 + hi * 10 + lo;
  }
  return v;
}

export function putBcdFreq(b, at, v) {
  for (let i = 0; i < 4; i++) {
    const two = v % 100;
    b[at + i] = (((two / 10) | 0) << 4) | (two % 10);
    v = Math.floor(v / 100);
  }
}

// 10 Hz units as MHz, three to five decimals: 145.500, 462.5625, 162.400.
export function freqText(v) {
  if (!v) return '';
  const whole = Math.floor(v / 100000);
  let frac = String(v % 100000).padStart(5, '0');
  while (frac.length > 3 && frac.endsWith('0')) frac = frac.slice(0, -1);
  return whole + '.' + frac;
}

// "145.5", "145.50000", "462.5625" or "145,5" as 10 Hz units; 0 for empty, -1 for text that is not a frequency.
export function parseFreq(text) {
  const t = String(text ?? '').trim().replace(',', '.');
  if (!t) return 0;
  if (!/^\d+(\.\d*)?$/.test(t)) return -1;
  return Math.round(parseFloat(t) * 1e5);
}

/* ---------------------------------------------------------------------------------------------- tones */

export const CTCSS = [
  630, 670, 693, 719, 744, 770, 797, 825, 854, 885, 915, 948, 974, 1000, 1035, 1072, 1109,
  1148, 1188, 1230, 1273, 1318, 1365, 1413, 1462, 1514, 1567, 1598, 1622, 1655, 1679, 1713,
  1738, 1773, 1799, 1835, 1862, 1899, 1928, 1966, 1995, 2035, 2065, 2107, 2181, 2257, 2291,
  2336, 2418, 2503, 2541,
];

// TONE_DcsCodes in src/radio/tones.c (octal there: D023 = 023 = 19), in the same order.
export const DCS = [
  19, 21, 22, 25, 26, 30, 35, 39, 41, 43, 44, 53, 57, 58, 59, 60, 76, 77, 78, 82, 85, 89, 90, 92,
  99, 101, 106, 109, 110, 114, 117, 122, 124, 133, 138, 147, 149, 150, 163, 164, 165, 166, 169, 170,
  173, 177, 179, 181, 182, 185, 188, 198, 201, 205, 213, 217, 218, 227, 230, 233, 238, 244, 245, 249,
  265, 266, 267, 275, 281, 282, 293, 294, 298, 300, 301, 306, 308, 309, 310, 323, 326, 334, 339, 342,
  346, 358, 373, 390, 394, 404, 407, 409, 410, 421, 428, 434, 436, 451, 458, 467, 473, 474, 476, 483,
  492,
];

export const TONE_NONE = 0, TONE_CTCSS = 1, TONE_DCS_N = 2, TONE_DCS_I = 3;

export function toneKind(t) {
  if (!t || t === 0xFFFF) return TONE_NONE;
  if (t >= 600) return t <= 3000 ? TONE_CTCSS : TONE_NONE;
  if (t <= DCS.length) return TONE_DCS_N;
  if (t <= 2 * DCS.length) return TONE_DCS_I;
  return TONE_NONE;
}

export function toneNormalise(t) { return toneKind(t) === TONE_NONE ? 0 : t; }

export function toneCode(t) {
  const k = toneKind(t);
  if (k === TONE_DCS_N) return DCS[t - 1];
  if (k === TONE_DCS_I) return DCS[t - 1 - DCS.length];
  return 0;
}

// "Off", "88.5", "D023N", "D023I" as src/radio/tones.c TONE_Format writes them.
export function toneText(t) {
  const k = toneKind(t);
  if (k === TONE_NONE) return 'Off';
  if (k === TONE_CTCSS) return (t / 10).toFixed(1);
  const c = toneCode(t);
  return 'D' + ((c >> 6) & 7) + ((c >> 3) & 7) + (c & 7) + (k === TONE_DCS_I ? 'I' : 'N');
}

// Every tone the radio holds, as {value, label}: what a select lists.
export function toneOptions() {
  const out = [{ value: 0, label: 'Off' }];
  for (const t of CTCSS) out.push({ value: t, label: (t / 10).toFixed(1) });
  DCS.forEach((c, i) => {
    const label = 'D' + ((c >> 6) & 7) + ((c >> 3) & 7) + (c & 7);
    out.push({ value: i + 1, label: label + 'N' });
    out.push({ value: i + 1 + DCS.length, label: label + 'I' });
  });
  return out;
}

// The CTCSS tone nearest a frequency in MHz, 0 if there is none within 0.05 Hz (src/radio/tones.c TONE_FromCtcss).
export function ctcssFromHz(hz) {
  const tenths = Math.round(hz * 10);
  let best = 0, bestD = 1e9;
  for (const t of CTCSS) {
    const d = Math.abs(t - tenths);
    if (d < bestD) { bestD = d; best = t; }
  }
  return bestD <= 5 ? best : 0;
}

/* ---------------------------------------------------------------------------------------------- channels */

function sum8(b, at) { return (b[at] + b[at + 1] + b[at + 2]) & 0xFF; }

export function decodeChannel(rec) {
  if (!rec || rec.length < CHANNEL_SIZE || rec[0] === 0xFF) return null;
  const rx = bcdFreq(rec);
  if (rx <= 0) return null;
  let tx = bcdFreq(rec, 4);
  if ((rec[4] & rec[5] & rec[6] & rec[7]) === 0xFF || tx < 0) tx = 0;
  else if (tx === 0) tx = rx;
  const hasExt = ((0x5A ^ sum8(rec, 16)) & 0xFF) === rec[19];
  let name = '';
  for (let i = 0; i < 12 && rec[20 + i] && rec[20 + i] !== 0xFF; i++) {
    const c = rec[20 + i];
    name += String.fromCharCode(c >= 0x20 && c < 0x7F ? c : 0x3F);
  }
  name = name.replace(/\s+$/, '');
  return {
    raw: rec.slice(0, CHANNEL_SIZE),
    rx, tx,
    rxTone: toneNormalise(u16(rec, 8)),
    txTone: toneNormalise(u16(rec, 10)),
    lowPower: (rec[14] & 3) !== 0,
    pttId: rec[13] & 3,
    narrow: (rec[15] & 0x40) !== 0,
    scan: (rec[15] & 0x04) !== 0,
    signal: rec[12],
    hasExt,
    mode: hasExt ? rec[16] : 0,
    mod: hasExt ? rec[17] & 3 : 0,
    modeIdx: hasExt ? (rec[17] >> 2) & 3 : 0,
    step: hasExt ? rec[17] >> 4 : 0,
    squelch: hasExt ? rec[18] & 15 : 0,
    name,
  };
}

// ch over old, as src/store/channels.c CHANNEL_Encode: a byte it does not model keeps its old value, and bytes
// 16-19 stay as they were unless the channel holds our own fields (hasExt).
export function encodeChannel(ch, old) {
  const rec = new Uint8Array(CHANNEL_SIZE);
  if (old && old.length >= CHANNEL_SIZE && old[0] !== 0xFF) rec.set(old.slice(0, CHANNEL_SIZE));
  putBcdFreq(rec, 0, ch.rx >>> 0);
  if (ch.tx) putBcdFreq(rec, 4, ch.tx >>> 0);
  else rec.fill(0xFF, 4, 8);
  put16(rec, 8, (ch.rxTone | 0) & 0xFFFF);
  put16(rec, 10, (ch.txTone | 0) & 0xFFFF);
  rec[13] = (rec[13] & ~3) | (ch.pttId & 3);
  rec[14] = (rec[14] & ~3) | (ch.lowPower ? 1 : 0);
  rec[15] = (rec[15] & ~0x44) | (ch.narrow ? 0x40 : 0) | (ch.scan ? 0x04 : 0);
  if (ch.hasExt) {
    rec[16] = ch.mode & 0xFF;
    rec[17] = ((ch.mod & 3) | ((ch.modeIdx & 3) << 2) | ((ch.step & 15) << 4)) & 0xFF;
    rec[18] = ch.squelch & 15;
    rec[19] = (0x5A ^ sum8(rec, 16)) & 0xFF;
  }
  for (let i = 0; i < 12; i++) {
    const c = i < ch.name.length ? ch.name.charCodeAt(i) : 0;
    rec[20 + i] = c >= 0x20 && c < 0x7F ? c : 0;
    if (!rec[20 + i]) {
      for (let j = i + 1; j < 12; j++) rec[20 + j] = 0;
      break;
    }
  }
  return rec;
}

export function newChannel(over = {}) {
  return {
    rx: 0, tx: 0, rxTone: 0, txTone: 0, lowPower: false, pttId: 0, narrow: false, scan: true,
    signal: 0, hasExt: false, mode: 0, mod: 0, modeIdx: 0, step: 4, squelch: 0, name: '', ...over,
  };
}

export function channelAt(cp, slot) {
  if (slot < 0 || slot >= CHANNEL_COUNT) return null;
  return cp.channels.subarray(slot * CHANNEL_SIZE, (slot + 1) * CHANNEL_SIZE);
}

export function getChannel(cp, slot) { return decodeChannel(channelAt(cp, slot)); }

export function setChannel(cp, slot, ch) {
  if (slot < 0 || slot >= CHANNEL_COUNT) return false;
  const rec = encodeChannel(ch, channelAt(cp, slot));
  cp.channels.set(rec, slot * CHANNEL_SIZE);
  return true;
}

export function clearChannel(cp, slot) {
  if (slot < 0 || slot >= CHANNEL_COUNT) return false;
  cp.channels.fill(0xFF, slot * CHANNEL_SIZE, (slot + 1) * CHANNEL_SIZE);
  return true;
}

// Every filled slot in order: [{slot, ch}].
export function channelList(cp) {
  const out = [];
  for (let i = 0; i < CHANNEL_COUNT; i++) {
    const ch = decodeChannel(channelAt(cp, i));
    if (ch) out.push({ slot: i, ch });
  }
  return out;
}

export function firstFreeSlot(cp, from = 0) {
  for (let i = Math.max(0, from); i < CHANNEL_COUNT; i++) if (channelAt(cp, i)[0] === 0xFF) return i;
  return -1;
}

/* ---------------------------------------------------------------------------------------------- validation */

export function freqProblem(f) {
  if (!f) return 'no frequency';
  if (f < FREQ_MIN) return 'below 18 MHz';
  if (f > FREQ_MAX) return 'above 1300 MHz';
  if (f > FREQ_GAP_LO && f < FREQ_GAP_HI) return 'in the gap between 660 and 840 MHz';
  if (f > FREQ_SAVED_MAX) return 'above 999.99999 MHz, which a channel cannot hold';
  return '';
}

export function inHamBand(f) {
  return HAM_BANDS.some(([lo, hi]) => f >= lo && f <= hi);
}

export function validateChannel(ch) {
  const errors = [], warnings = [];
  const p = freqProblem(ch.rx);
  if (p) errors.push('Receive: ' + p + '.');
  if (ch.tx) {
    const q = freqProblem(ch.tx);
    if (q) errors.push('Transmit: ' + q + '.');
    else if (!inHamBand(ch.tx)) warnings.push('Transmit outside the amateur bands: the radio refuses it unless its TX lock allows it.');
  }
  if (ch.name.length > 12) errors.push('The name holds 12 characters.');
  if (/[^\x20-\x7E]/.test(ch.name)) errors.push('The name is plain ASCII only.');
  if (toneKind(ch.rxTone) === TONE_NONE && ch.rxTone) errors.push('The receive tone is not one the radio has.');
  if (toneKind(ch.txTone) === TONE_NONE && ch.txTone) errors.push('The transmit tone is not one the radio has.');
  if (ch.step > 8) errors.push('The step is not one the radio has.');
  if (ch.squelch > 9) errors.push('The squelch is 0 to 9.');
  return { errors, warnings };
}

/* ---------------------------------------------------------------------------------------------- settings */

// Only settings whose byte and value list this page can confirm from src/app/app.c (SET_ITEMS) and
// src/store/settings.h. Everything else in the 64 bytes is left exactly as it is.
const onOff = ['Off', 'On'];
export const SETTINGS = [
  { off: 0x00, name: 'Squelch', kind: 'number', min: 0, max: 9 },
  { off: 0x01, name: 'Battery save', kind: 'list', options: onOff },
  { off: 0x03, name: 'Backlight', kind: 'list', options: ['Always', '5 s', '10 s', '15 s', '20 s'] },
  { off: 0x04, name: 'Dual watch', kind: 'list', options: onOff },
  { off: 0x05, name: 'TX timeout', kind: 'list', options: ['Off', '15 s', '30 s', '45 s', '60 s', '75 s', '90 s', '105 s', '120 s', '135 s', '150 s', '165 s', '180 s'] },
  { off: 0x06, name: 'Beep', kind: 'list', options: onOff },
  { off: 0x09, name: 'Sidetone', kind: 'list', options: ['Off', 'Keys', 'PTT ID', 'Both'] },
  { off: 0x0A, name: 'Scan mode', kind: 'list', options: ['Time', 'Carrier', 'Search'] },
  { off: 0x0B, name: 'PTT ID (VFO)', kind: 'list', options: ['Off', 'At start', 'At end', 'Both'] },
  { off: 0x0D, name: 'Show A as', kind: 'list', options: ['Name', 'Frequency', 'Number'] },
  { off: 0x0E, name: 'Show B as', kind: 'list', options: ['Name', 'Frequency', 'Number'] },
  { off: 0x0F, name: 'Busy lock', kind: 'list', options: onOff },
  { off: 0x10, name: 'Auto lock', kind: 'list', options: onOff },
  { off: 0x14, name: 'Tail elimination', kind: 'list', options: onOff },
  { off: 0x15, name: 'Repeater tail', kind: 'list', options: ['0 ms', '100 ms', '200 ms', '300 ms', '400 ms', '500 ms', '600 ms', '700 ms', '800 ms', '900 ms', '1000 ms'] },
  { off: 0x17, name: 'Roger beep', kind: 'list', options: onOff },
  { off: 0x18, name: 'Active side', kind: 'list', options: ['A', 'B'] },
  { off: 0x1B, name: 'Key lock', kind: 'list', options: onOff },
  { off: 0x3A, name: 'VOX', kind: 'list', options: onOff },
  { off: 0x02, name: 'VOX level', kind: 'list', options: ['1', '2', '3', '4', '5', '6', '7', '8', '9'] },
  { off: 0x20, name: 'VOX delay', kind: 'list', options: ['500 ms', '600 ms', '700 ms', '800 ms', '900 ms', '1000 ms', '1100 ms', '1200 ms', '1300 ms', '1400 ms', '1500 ms', '1600 ms', '1700 ms', '1800 ms', '1900 ms', '2000 ms'] },
  { off: 0x39, name: 'DTMF hold', kind: 'list', options: ['3 s', '4 s', '5 s', '6 s', '7 s', '8 s', '9 s', '10 s'] },
  { off: 0x21, name: 'Menu exit', kind: 'list', options: ['5 s', '10 s', '15 s', '20 s', '25 s', '30 s', '35 s', '40 s', '45 s', '50 s', '60 s'] },
];

export function setSetting(cp, def, value) {
  const v = Math.max(0, Math.min(255, value | 0));
  cp.settings[def.off] = v;
}

export function settingText(def, value) {
  if (def.kind === 'number') return value <= def.max ? String(value) : `Unknown (${value})`;
  return value < def.options.length ? def.options[value] : `Unknown (${value})`;
}

/* ---------------------------------------------------------------------------------------------- DTMF, ANI */

export const DTMF_CODES = '0123456789ABCD*#';
export const SEPARATORS = ['A', 'B', 'C', 'D', '*', '#'];
export const GROUP_CODES = ['None', 'A', 'B', 'C', 'D', '*', '#'];
export const DTMF_TIMES = ['50 ms', '100 ms', '200 ms', '300 ms', '400 ms', '500 ms'];   // radio/dtmfseq.h

// A code list holds 0-15 (0-9, A-D, *, #), 0xFF ending (radio/dtmfseq.h), the ID at 0xA000 as the two lists at
// 0xA180 and 0xA190 (store/settings.h).
function codeList(b, at, n) {
  let s = '';
  for (let i = 0; i < n && b[at + i] !== 0xFF; i++) {
    const k = b[at + i];
    s += k < DTMF_CODES.length ? DTMF_CODES[k] : '?';
  }
  return s;
}

export function decodeAni(buf) {
  return {
    id: codeList(buf, 0, 5),
    pttUp: (buf[6] & 1) !== 0,
    pttDown: (buf[6] & 2) !== 0,
    codeTime: buf[7] <= 5 ? buf[7] : 0,
    gapTime: buf[8] <= 5 ? buf[8] : 0,
    separator: buf[9] <= 5 ? buf[9] : 0,
    group: buf[10] <= 6 ? buf[10] : 0,
    up: codeList(buf, 0x180, 16),
    down: codeList(buf, 0x190, 16),
  };
}

// Writes only the bytes this page models: 0-4 the ID codes, 6 the PTT-ID bits, 7-10 the times and codes, and the
// two code lists at 0x180 and 0x190. Byte 5 of the ANI block is not traced (settings.h), so it is kept.
export function encodeAni(ani, buf) {
  const out = buf.slice();
  for (const [at, s, n] of [[0, ani.id, 5], [0x180, ani.up, 16], [0x190, ani.down, 16]]) {
    out.fill(0xFF, at, at + n);
    for (let i = 0; i < n && i < s.length; i++) {
      const k = DTMF_CODES.indexOf(s[i]);
      if (k >= 0) out[at + i] = k;
    }
  }
  out[6] = (out[6] & ~3) | (ani.pttUp ? 1 : 0) | (ani.pttDown ? 2 : 0);
  out[7] = ani.codeTime & 7;
  out[8] = ani.gapTime & 7;
  out[9] = ani.separator & 7;
  out[10] = ani.group & 7;
  return out;
}

/* ---------------------------------------------------------------------------------------------- VFOs */

export function decodeVfo(rec) {
  const v = { freq: 0, offset: 0, shift: 0, rxTone: 0, txTone: 0, power: 0, narrow: false, step: 4, squelch: 0xFF };
  let f = 0;
  for (let i = 0; i < 8; i++) {
    if (rec[i] > 9) return null;
    f = f * 10 + rec[i];
  }
  if (!f) return null;
  v.freq = f;
  let off = 0, ok = true;
  for (let i = 0; i < 7; i++) {
    if (rec[20 + i] > 9) { ok = false; break; }
    off = off * 10 + rec[20 + i];
  }
  v.offset = ok ? off * 10 : 0;
  const sh = (rec[14] >> 5) & 3;
  v.shift = sh === 1 ? 1 : sh === 2 ? -1 : 0;
  v.rxTone = toneNormalise(u16(rec, 8));
  v.txTone = toneNormalise(u16(rec, 10));
  v.power = rec[16] ? 1 : 0;
  v.narrow = (rec[17] & 0x40) !== 0;
  v.step = rec[19] <= 8 ? rec[19] : 4;
  v.squelch = (rec[31] & 0xF0) === 0xA0 && (rec[31] & 0x0F) <= 9 ? rec[31] & 0x0F : 0xFF;
  return v;
}

function putDigits(b, at, n, v) {
  for (let i = n - 1; i >= 0; i--) { b[at + i] = v % 10; v = Math.floor(v / 10); }
}

// Byte 18 is not traced (settings.h): kept while the frequency is unchanged; else 4 on airband, 0 elsewhere.
export function encodeVfo(rec, v) {
  const out = rec.slice();
  const old = decodeVfo(rec);
  out[18] = old && old.freq === v.freq ? rec[18] : v.freq >= 10800000 && v.freq < 13600000 ? 4 : 0;
  putDigits(out, 0, 8, v.freq);
  put16(out, 8, v.rxTone | 0);
  put16(out, 10, v.txTone | 0);
  out[14] = (out[14] & ~0x60) | (v.shift > 0 ? 0x20 : v.shift < 0 ? 0x40 : 0);
  out[16] = v.power ? 1 : 0;
  out[17] = (out[17] & ~0x40) | (v.narrow ? 0x40 : 0);
  out[19] = v.step & 15;
  if (v.squelch <= 9) out[31] = 0xA0 | v.squelch;
  putDigits(out, 20, 7, Math.floor(v.offset / 10));
  return out;
}

/* ---------------------------------------------------------------------------------------------- codeplug */

export function blankCodeplug() {
  return {
    channels: new Uint8Array(AREAS.channels.len).fill(0xFF),
    vfo: new Uint8Array(AREAS.vfo.len),
    settings: new Uint8Array(AREAS.settings.len),
    dtmf: new Uint8Array(AREAS.dtmf.len).fill(0xFF),
    source: '',
  };
}

export function cloneCodeplug(cp) {
  return {
    channels: cp.channels.slice(), vfo: cp.vfo.slice(), settings: cp.settings.slice(), dtmf: cp.dtmf.slice(),
    source: cp.source || '',
  };
}

export function sameCodeplug(a, b) {
  if (!a || !b) return false;
  return Object.keys(AREAS).every(k => a[k].length === b[k].length && a[k].every((v, i) => v === b[k][i]));
}

/* ---------------------------------------------------------------------------------------------- changes */

function writeAllowed(addr, len) {
  for (const area of Object.values(AREAS)) {
    if (addr >= area.addr && addr + len <= area.addr + area.len) return true;
  }
  return false;
}

// The 64-byte blocks that differ between two codeplugs, in address order.
export function changedBlocks(radio, edited) {
  const out = [];
  for (const [name, area] of Object.entries(AREAS)) {
    const a = radio[name], b = edited[name];
    if (!a || !b) continue;
    for (let off = 0; off < area.len; off += BLOCK) {
      const n = Math.min(BLOCK, area.len - off);
      let diff = false;
      for (let i = 0; i < n; i++) if (a[off + i] !== b[off + i]) { diff = true; break; }
      if (!diff) continue;
      const data = new Uint8Array(n);
      data.set(b.subarray(off, off + n));
      out.push({ area: name, addr: area.addr + off, data });
    }
  }
  return out;
}

// What a write would do, for the page to show before it asks.
export function changeSummary(radio, edited) {
  let added = 0, changed = 0, removed = 0;
  for (let i = 0; i < CHANNEL_COUNT; i++) {
    const a = decodeChannel(channelAt(radio, i)), b = decodeChannel(channelAt(edited, i));
    if (!a && b) added++;
    else if (a && !b) removed++;
    else if (a && b) {
      const x = channelAt(radio, i), y = channelAt(edited, i);
      for (let k = 0; k < CHANNEL_SIZE; k++) if (x[k] !== y[k]) { changed++; break; }
    }
  }
  const bytes = (k) => radio[k].reduce((n, v, i) => n + (v !== edited[k][i] ? 1 : 0), 0);
  return {
    added, changed, removed,
    settings: bytes('settings'), vfo: bytes('vfo'), dtmf: bytes('dtmf'),
    blocks: changedBlocks(radio, edited).length,
  };
}

export function summaryText(s) {
  const parts = [`${s.added} channel${s.added === 1 ? '' : 's'} added`,
    `${s.changed} changed`, `${s.removed} removed`];
  if (s.settings) parts.push(`${s.settings} setting byte${s.settings === 1 ? '' : 's'} changed`);
  if (s.vfo) parts.push('the VFOs changed');
  if (s.dtmf) parts.push('DTMF or ANI changed');
  return `${parts.join(', ')}. ${s.blocks} block${s.blocks === 1 ? '' : 's'} written.`;
}

/* ---------------------------------------------------------------------------------------------- the cable */

const KEY = [0x43, 0x4F, 0x20, 0x37];   // "CO 7"
const ACK = 0x06;

// XOR with "CO 7", the key byte cycling, except where the key byte is a space or the data byte is 00, FF, the key
// byte or its inverse. Its own inverse (src/app/program.c scramble).
export function scramble(bytes, base = 0) {
  const out = new Uint8Array(bytes.length);
  for (let i = 0; i < bytes.length; i++) {
    const k = KEY[(base + i) & 3], b = bytes[i];
    out[i] = k !== 0x20 && b !== 0x00 && b !== 0xFF && b !== k && b !== ((~k) & 0xFF) ? b ^ k : b;
  }
  return out;
}

const now = () => (globalThis.performance ? performance.now() : Date.now());
const sleep = ms => new Promise(r => setTimeout(r, ms));

async function readN(link, n, ms) {
  const end = now() + ms;
  let buf = new Uint8Array(0);
  while (buf.length < n && now() < end) {
    const got = await link.read(Math.max(1, Math.min(250, end - now())));
    if (got && got.length) {
      const b = new Uint8Array(buf.length + got.length);
      b.set(buf); b.set(got, buf.length); buf = b;
    } else {
      await sleep(2);
    }
  }
  return buf;
}

async function readAck(link, what, ms = 3000) {
  const r = await readN(link, 1, ms);
  if (!r.length) throw new Error(`no answer ${what}`);
  if (r[0] !== ACK) throw new Error(`the radio refused ${what} (0x${r[0].toString(16)}). Is the radio built with saving?`);
}

// The radio looks for the hello in its main loop (src/app/program.c PROGRAM_Poll).
export async function hello(link, log = () => {}) {
  const text = new TextEncoder().encode(HELLO_TEXT);
  for (let i = 0; i < 4; i++) {
    await link.read(0);
    await link.write(text);
    const r = await readN(link, 1, 1500);
    if (r.length && r[r.length - 1] === ACK) return true;
    log(`no answer to the hello (try ${i + 1} of 4)`);
  }
  throw new Error('The radio did not answer. It has to be on and running Open-UV5R-Mini, on its main screen, with ' +
    'the cable in. Another program may hold the cable.');
}

export async function end(link) { try { await link.write(new Uint8Array([0x45])); } catch { /* it ends on quiet too */ } }

export async function readBlock(link, addr, len) {
  if (!writeAllowed(addr, len) || addr + len > 0x10000) throw new Error(`refusing to read 0x${addr.toString(16)}`);
  await link.write(new Uint8Array([0x52, addr >> 8, addr & 0xFF, len]));
  const r = await readN(link, 4 + len, 3000);
  if (r.length < 4 + len) throw new Error(`no answer for the read at 0x${addr.toString(16)}`);
  if (r[0] !== 0x52 || ((r[1] << 8) | r[2]) !== addr) throw new Error(`the reply at 0x${addr.toString(16)} is for another address`);
  return scramble(r.subarray(4, 4 + len));
}

export async function writeBlock(link, addr, data) {
  if (!writeAllowed(addr, data.length)) throw new Error(`refusing to write 0x${addr.toString(16)}`);
  const f = new Uint8Array(4 + data.length);
  f.set([0x57, addr >> 8, addr & 0xFF, data.length]);
  f.set(scramble(data), 4);
  await link.write(f);
  await readAck(link, `the block at 0x${addr.toString(16)}`);
}

// All four areas, in whole 64-byte blocks. The link is left open (end it with end()).
export async function readCodeplug(link, { progress = () => {}, log = () => {} } = {}) {
  await hello(link, log);
  const cp = blankCodeplug();
  const total = Object.values(AREAS).reduce((n, a) => n + a.len, 0);
  let done = 0;
  for (const [name, area] of Object.entries(AREAS)) {
    for (let off = 0; off < area.len; off += BLOCK) {
      const n = Math.min(BLOCK, area.len - off);
      const data = await readBlock(link, area.addr + off, n);
      cp[name].set(data, off);
      done += n;
      progress(done / total);
    }
  }
  cp.source = 'radio';
  return cp;
}

// Write what changed, then read every written block back and compare (the page's safety rule 3).
// A session ends by itself after 3 s of quiet (program.c), which a confirm box easily takes, and what the radio holds in
// its sector buffer reaches the flash only when the session ends. So: a new session to write, and another to read back.
async function reopen(link, log) {
  await end(link);
  await new Promise(r => setTimeout(r, 400));
  await hello(link, log);
}

export async function writeChanges(link, changes, { progress = () => {}, readBack = true, log = () => {} } = {}) {
  await reopen(link, log);
  for (let i = 0; i < changes.length; i++) {
    const c = changes[i];
    await writeBlock(link, c.addr, c.data);
    if (log && i % 25 === 0) log(`written 0x${c.addr.toString(16)}`);
    progress((i + 1) / changes.length);
  }
  if (readBack) {
    await reopen(link, log);
    for (const c of changes) {
      const back = await readBlock(link, c.addr, c.data.length);
      for (let i = 0; i < c.data.length; i++) {
        if (back[i] !== c.data[i]) throw new Error(`the read back differs at 0x${(c.addr + i).toString(16)}`);
      }
    }
  }
  return changes.length;
}

/* ---------------------------------------------------------------------------------------------- CHIRP CSV */

export const CSV_HEAD = ['Location', 'Name', 'Frequency', 'Duplex', 'Offset', 'Tone', 'rToneFreq', 'cToneFreq',
  'DtcsCode', 'DtcsPolarity', 'RxDtcsCode', 'CrossMode', 'Mode', 'TStep', 'Skip', 'Power', 'Comment', 'URCALL',
  'RPT1CALL', 'RPT2CALL', 'DVCODE'];            // chirp_common.Memory.CSV_FORMAT

function csvCell(v) {
  const s = String(v ?? '');
  return /[",\r\n]/.test(s) ? '"' + s.replace(/"/g, '""') + '"' : s;
}

function csvRows(text) {
  const rows = [];
  let row = [], cell = '', quoted = false;
  for (let i = 0; i < text.length; i++) {
    const c = text[i];
    if (quoted) {
      if (c === '"' && text[i + 1] === '"') { cell += '"'; i++; }
      else if (c === '"') quoted = false;
      else cell += c;
    } else if (c === '"') quoted = true;
    else if (c === ',') { row.push(cell); cell = ''; }
    else if (c === '\n' || c === '\r') {
      if (c === '\r' && text[i + 1] === '\n') i++;
      row.push(cell); cell = '';
      if (row.length > 1 || row[0] !== '') rows.push(row);
      row = [];
    } else cell += c;
  }
  row.push(cell);
  if (row.length > 1 || row[0] !== '') rows.push(row);
  return rows;
}

// CHIRP's meaning of its tone columns (chirp_common.split_tone_decode): "Tone" sends rToneFreq, "TSQL" uses cToneFreq
// both ways, "DTCS" one code both ways, and "Cross" names each side: send first, receive after "->". The tone and code
// columns must always hold a value: CHIRP refuses a row with one left empty.
function csvTones(ch) {
  const tx = toneKind(ch.txTone), rx = toneKind(ch.rxTone);
  const dcs = k => k === TONE_DCS_N || k === TONE_DCS_I;
  const code = t => { const c = toneCode(t); return String((c >> 6) & 7) + ((c >> 3) & 7) + (c & 7); };
  const hz = t => (t / 10).toFixed(1);
  const o = { tone: '', r: '88.5', c: '88.5', code: '023', pol: 'NN', rxCode: '023', cross: 'Tone->Tone' };
  o.pol = (tx === TONE_DCS_I ? 'R' : 'N') + (rx === TONE_DCS_I ? 'R' : 'N');
  if (tx === TONE_NONE && rx === TONE_NONE) return o;
  if (tx === TONE_CTCSS && rx === TONE_NONE) return { ...o, tone: 'Tone', r: hz(ch.txTone) };
  if (tx === TONE_CTCSS && rx === TONE_CTCSS && ch.txTone === ch.rxTone) return { ...o, tone: 'TSQL', c: hz(ch.txTone) };
  if (dcs(tx) && dcs(rx) && toneCode(ch.txTone) === toneCode(ch.rxTone)) return { ...o, tone: 'DTCS', code: code(ch.txTone) };
  if (tx === TONE_CTCSS) o.r = hz(ch.txTone);
  if (dcs(tx)) o.code = code(ch.txTone);
  if (rx === TONE_CTCSS) o.c = hz(ch.rxTone);
  if (dcs(rx)) o.rxCode = code(ch.rxTone);
  const side = k => k === TONE_CTCSS ? 'Tone' : dcs(k) ? 'DTCS' : '';
  return { ...o, tone: 'Cross', cross: side(tx) + '->' + side(rx) };
}

export function csvFromCodeplug(cp) {
  const lines = [CSV_HEAD.join(',')];
  let loc = 0;
  for (const { slot, ch } of channelList(cp)) {
    loc++;
    const t = csvTones(ch);
    const offset = ch.tx && ch.tx !== ch.rx ? Math.abs(ch.tx - ch.rx) : 0;
    lines.push([
      slot + 1, ch.name, (ch.rx / 1e5).toFixed(5),
      ch.tx === 0 ? 'off' : ch.tx === ch.rx ? '' : ch.tx > ch.rx ? '+' : '-',
      (offset / 1e5).toFixed(6), t.tone, t.r, t.c, t.code, t.pol, t.rxCode, t.cross,
      ch.narrow ? 'NFM' : 'FM', ((ch.hasExt && STEPS[ch.step]) || 500) / 100 + '',
      ch.scan ? '' : 'S', ch.lowPower ? '1.0W' : '5.0W', '', '', '', '', '',
    ].map(csvCell).join(','));
    if (loc > CHANNEL_COUNT) break;
  }
  return lines.join('\r\n') + '\r\n';
}

function ctcssFromText(text) {
  const v = parseFloat(String(text ?? '').replace(',', '.'));
  return Number.isFinite(v) ? ctcssFromHz(v) : 0;
}

function dcsFromText(code, reversed) {
  const digits = String(code ?? '').trim();
  if (!/^[0-7]{1,3}$/.test(digits)) return 0;
  const n = parseInt(digits, 8);
  const i = DCS.indexOf(n);
  return i < 0 ? 0 : i + 1 + (reversed ? DCS.length : 0);
}

// A CHIRP generic CSV (chirp/drivers, the "Generic CSV" format) as channels: [{slot, ch}]. slot is -1 for a row
// without a usable Location. Cross tones are not imported: the generic CSV has no CrossMode.
export function channelsFromCsv(text) {
  const rows = csvRows(String(text ?? ''));
  if (!rows.length) throw new Error('the file is empty');
  const head = rows.shift().map(h => h.trim().toLowerCase());
  if (!['location', 'name', 'frequency'].every(k => head.includes(k))) {
    throw new Error('this is not a CHIRP CSV file: no Location, Name and Frequency columns');
  }
  const at = k => head.indexOf(k);
  const get = (row, k) => (at(k) >= 0 ? (row[at(k)] ?? '').trim() : '');
  const out = [];
  for (const row of rows) {
    if (!row.some(c => c.trim())) continue;
    const f = parseFreq(get(row, 'frequency'));
    if (f <= 0) continue;
    const duplex = get(row, 'duplex').toLowerCase();
    const offset = parseFreq(get(row, 'offset')) || 0;
    let tx = f;
    if (duplex === 'off') tx = 0;
    else if (duplex === '+') tx = f + offset;
    else if (duplex === '-') tx = f - offset;
    const mode = get(row, 'mode').toUpperCase();
    const pol = (get(row, 'dtcspolarity') || 'NN').toUpperCase();
    const ch = newChannel({
      rx: f, tx,
      name: get(row, 'name').slice(0, 12),
      narrow: mode === 'NFM',
      scan: get(row, 'skip').toUpperCase() !== 'S',
      lowPower: false,
      pttId: 0,
      hasExt: false,
    });
    const tone = get(row, 'tone').toLowerCase();
    const rtone = () => ctcssFromText(get(row, 'rtonefreq')), ctone = () => ctcssFromText(get(row, 'ctonefreq'));
    const dtx = () => dcsFromText(get(row, 'dtcscode'), pol[0] === 'R');
    const drx = column => dcsFromText(get(row, column), pol[1] === 'R');
    if (tone === 'tone') ch.txTone = rtone();
    else if (tone === 'tsql') ch.txTone = ch.rxTone = ctone();
    else if (tone === 'tsql-r') ch.txTone = ctone();        // the radio has no reversed squelch
    else if (tone === 'dtcs') { ch.txTone = dtx(); ch.rxTone = drx('dtcscode'); }
    else if (tone === 'dtcs-r') ch.txTone = dtx();
    else if (tone === 'cross') {
      const [t, r] = (get(row, 'crossmode') || 'Tone->Tone').toLowerCase().split('->');
      ch.txTone = t === 'tone' ? rtone() : t === 'dtcs' ? dtx() : 0;
      ch.rxTone = r === 'tone' ? ctone() : r === 'dtcs' ? drx('rxdtcscode') : 0;
    }
    const watts = parseFloat(get(row, 'power'));
    if (Number.isFinite(watts)) ch.lowPower = watts < 3;
    const step = parseFloat(get(row, 'tstep'));
    if (Number.isFinite(step)) {
      const i = STEPS.findIndex(s => Math.abs(s / 100 - step) < 0.01);
      if (i >= 0) { ch.hasExt = true; ch.step = i; ch.mod = 0; ch.squelch = 0; }
    }
    const loc = parseInt(get(row, 'location'), 10);
    out.push({ slot: Number.isFinite(loc) && loc >= 1 && loc <= CHANNEL_COUNT ? loc - 1 : -1, ch });
  }
  return out;
}

// Put imported channels into a codeplug: each where its Location says, the others (and occupied places) in the
// first free slots.
export function applyCsv(cp, rows) {
  let placed = 0, moved = 0;
  for (const { slot, ch } of rows) {
    let at = slot >= 0 && channelAt(cp, slot)[0] === 0xFF ? slot : firstFreeSlot(cp);
    if (at < 0) break;
    if (slot >= 0 && at !== slot) moved++;
    setChannel(cp, at, ch);
    placed++;
  }
  return { placed, moved };
}

/* ---------------------------------------------------------------------------------------------- backup file */

function b64encode(bytes) {
  if (typeof Buffer !== 'undefined') return Buffer.from(bytes).toString('base64');
  let s = '';
  for (let i = 0; i < bytes.length; i += 0x8000) s += String.fromCharCode.apply(null, bytes.subarray(i, i + 0x8000));
  return btoa(s);
}

function b64decode(text) {
  if (typeof Buffer !== 'undefined') return new Uint8Array(Buffer.from(String(text), 'base64'));
  const s = atob(String(text));
  const out = new Uint8Array(s.length);
  for (let i = 0; i < s.length; i++) out[i] = s.charCodeAt(i);
  return out;
}

export const BACKUP_FORMAT = 'open-uv5r-mini-cps';

// The page's own file: the four areas as they are, base64, so nothing is lost (safety rule 4).
export function toBackup(cp, note = '') {
  const areas = {};
  for (const k of Object.keys(AREAS)) areas[k] = b64encode(cp[k]);
  return { format: BACKUP_FORMAT, version: 1, saved: new Date().toISOString(), note, areas };
}

export function fromBackup(obj) {
  if (!obj || obj.format !== BACKUP_FORMAT) throw new Error('this is not a CPS backup file');
  if (obj.version !== 1) throw new Error(`a backup of version ${obj.version}, not 1`);
  const cp = blankCodeplug();
  for (const [k, area] of Object.entries(AREAS)) {
    if (typeof obj.areas?.[k] !== 'string') throw new Error(`the backup has no ${k}`);
    const b = b64decode(obj.areas[k]);
    if (b.length !== area.len) throw new Error(`the backup's ${k} is ${b.length} bytes, not ${area.len}`);
    cp[k] = b;
  }
  cp.source = obj.note || 'file';
  return cp;
}

/* ---------------------------------------------------------------------------------------------- presets */

// Receive-only where the public may not transmit: NOAA, FRS, GMRS by default, MURS by default, marine.
export const PRESETS = [
  { id: 'noaa', name: 'NOAA weather (receive only)', rxOnly: true, note: 'Seven weather channels, receive only.',
    channels: [['WX1', 16240000], ['WX2', 16242500], ['WX3', 16245000], ['WX4', 16247500], ['WX5', 16250000],
      ['WX6', 16252500], ['WX7', 16255000]] },
  { id: 'call', name: '2 m and 70 cm calling', rxOnly: false, note: 'The national simplex calling frequencies.',
    channels: [['CALL 2M', 14652000], ['CALL 70', 44600000]] },
  { id: 'frs', name: 'FRS (receive only)', rxOnly: true, note: 'The 22 US FRS channels, receive only.',
    channels: [46256250, 46258750, 46261250, 46263750, 46266250, 46268750, 46271250, 46756250, 46758750, 46761250,
      46763750, 46766250, 46768750, 46771250, 46255000, 46257500, 46260000, 46262500, 46265000, 46267500, 46270000,
      46272500].map((f, i) => ['FRS ' + (i + 1), f]) },
  { id: 'gmrs', name: 'GMRS (receive only)', rxOnly: true, note: 'The 16 US GMRS channels, receive only.',
    channels: [46255000, 46257500, 46260000, 46262500, 46265000, 46267500, 46270000, 46272500, 46755000, 46757500,
      46760000, 46762500, 46765000, 46767500, 46770000, 46772500].map((f, i) => ['GMRS ' + (i + 1), f]) },
  { id: 'murs', name: 'MURS (receive only)', rxOnly: true, note: 'The 5 US MURS channels, receive only.',
    channels: [15182000, 15188000, 15194000, 15457000, 15460000].map((f, i) => ['MURS ' + (i + 1), f]) },
  { id: 'marine', name: 'Marine VHF (receive only)', rxOnly: true, note: 'Channels 1 to 17, receive only.',
    channels: [15605000, 15610000, 15615000, 15620000, 15625000, 15630000, 15635000, 15640000, 15645000, 15650000,
      15655000, 15660000, 15665000, 15670000, 15675000, 15680000, 15685000].map((f, i) => ['MAR ' + (i + 1), f]) },
];

export function presetChannels(preset, rxOnly = preset.rxOnly) {
  return preset.channels.map(([name, f]) => newChannel({ rx: f, tx: rxOnly ? 0 : f, name, scan: true }));
}

export function insertPreset(cp, preset, rxOnly) {
  const list = presetChannels(preset, rxOnly);
  let n = 0;
  for (const ch of list) {
    const at = firstFreeSlot(cp);
    if (at < 0) break;
    setChannel(cp, at, ch);
    n++;
  }
  return n;
}

/* ---------------------------------------------------------------------------------------------- sorting */

// Put the given slots' channels back in a new order, in the same slots. key: 'freq' or 'name'. The 32-byte records
// move as they are, so every byte the page does not model goes with its channel.
export function sortSlots(cp, slots, key) {
  const items = slots.map(slot => ({ slot, rec: channelAt(cp, slot).slice(), ch: getChannel(cp, slot) })).filter(x => x.ch);
  items.sort((a, b) => key === 'name'
    ? (a.ch.name || '').localeCompare(b.ch.name || '', undefined, { sensitivity: 'base' }) || a.ch.rx - b.ch.rx
    : a.ch.rx - b.ch.rx || (a.ch.name || '').localeCompare(b.ch.name || ''));
  items.forEach((x, i) => cp.channels.set(x.rec, slots[i] * CHANNEL_SIZE));
  return items.length;
}

// Move every used channel to the lowest free slots, in order, records as they are.
export function compact(cp) {
  const recs = channelList(cp).map(x => channelAt(cp, x.slot).slice());
  cp.channels.fill(0xFF);
  recs.forEach((rec, i) => cp.channels.set(rec, i * CHANNEL_SIZE));
  return recs.length;
}
