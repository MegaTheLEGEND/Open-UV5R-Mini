// The radio's settings and power-on picture over the remote link (src/app/remset.h). The radio lists what it has, so
// this knows no setting by name: a new one in the firmware, or one that isn't there, needs nothing here.
// link: lib/remote.js's SerialRemote or BleRemote.
import { PIC_BYTES } from './radio.js';

const LINE = 96;                         // picture bytes a line
export class NoSettings extends Error {}

async function cmd(link, line, ms = 5000) {
  try { return await link.cmd(line, ms); } catch (e) { throw new Error(e.message.replace(/^err /, '')); }
}

export async function readConf(link) {
  let lines;
  try { lines = await link.cmd('set'); } catch (e) {
    if (e.message.startsWith('err')) throw new NoSettings('this firmware does not list its settings');
    throw e;
  }
  const c = { save: false, boot: 0, sections: [] };
  for (const l of lines) {
    const w = l.split(' ');
    if (w[0] === 'conf') for (const kv of w.slice(1)) {
      const [k, v] = kv.split('=');
      if (k === 'save') c.save = v === '1'; else if (k === 'boot') c.boot = +v;
    } else if (w[0] === 'sec') c.sections.push({ id: +w[1], name: w.slice(3).join(' '), rows: [] });
  }
  return c;
}

export function parseRow(l) {
  const m = /^set (\d+) (\w+) (-?\d+) (-?\d+) ([^|]*)\|(.*)$/.exec(l);
  return m && { id: +m[1], kind: m[2], a: +m[3], b: +m[4], name: m[5], value: m[6] };
}

export async function readSection(link, id) {
  const rows = [];
  for (let more = true; more;) {
    const lines = await cmd(link, `set sec ${id} ${rows.length}`), n = rows.length;
    more = lines[lines.length - 1] === 'more';
    for (const l of lines) { const r = parseRow(l); if (r) rows.push(r); }
    if (more && rows.length === n) break;
  }
  return rows;
}

export async function readOptions(link, row) {
  const out = [];
  while (out.length < row.a) {
    const lines = await cmd(link, `set opt ${row.id} ${out.length}`), n = out.length;
    for (const l of lines) if (l.startsWith('opt ')) out.push(...l.slice(4).split('|'));
    if (out.length === n) break;
  }
  return out;
}

// the row as the radio has it now
export async function putSetting(link, id, value) {
  const lines = await cmd(link, `set put ${id} ${value}`);
  return parseRow(lines[lines.length - 1] || '');
}

const b64 = b => btoa(String.fromCharCode(...b));

export async function readBoot(link, { progress = () => {} } = {}) {
  const out = new Uint8Array(PIC_BYTES), many = link.window === 1 ? 2 : 4;   // window 1: Bluetooth
  for (let off = 0; off < PIC_BYTES;) {
    const start = off;
    for (const l of await cmd(link, `boot r ${off} ${many}`)) {
      const w = l.split(' ');
      if (w[0] !== 'd' || +w[1] !== off) continue;
      const d = Uint8Array.from(atob(w[2]), c => c.charCodeAt(0));
      out.set(d.subarray(0, PIC_BYTES - off), off);
      off += d.length;
    }
    if (off === start) throw new Error('no picture data at ' + off);
    progress(Math.min(1, off / PIC_BYTES));
  }
  return out;
}

export async function writeBoot(link, pix, { progress = () => {} } = {}) {
  if (pix.length !== PIC_BYTES) throw new Error('a picture is ' + PIC_BYTES + ' bytes');
  for (let off = 0; off < PIC_BYTES; off += LINE) {
    await cmd(link, `boot w ${off} ${b64(pix.subarray(off, off + LINE))}`);
    progress(off / PIC_BYTES / 2);
  }
  await cmd(link, 'boot end');
  const back = await readBoot(link, { progress: p => progress(0.5 + p / 2) });
  for (let i = 0; i < PIC_BYTES; i++) if (back[i] !== pix[i]) throw new Error('read back differs at byte ' + i);
}
