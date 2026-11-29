// Updates a running radio: single apps or the system (docs/PATCH-UPDATE.md). The same steps as tools/radio_update.py.
// link: lib/remote.js's SerialRemote or BleRemote (cmd, exclusive, send, onReply).
import { SYS_LEN, systemOf, headOf, modulesOf, sectorSum, makePatch } from './patch.js';

const CHUNK = 96;                        // bytes of data a line
const hex = v => (v >>> 0).toString(16).toUpperCase();
const b64 = b => btoa(String.fromCharCode(...b));

export class Refused extends Error {}

async function cmd(link, line, ms = 5000) {
  try { return await link.cmd('up ' + line, ms); } catch (e) {
    throw new Refused(e.lines?.length && e.lines[e.lines.length - 1].startsWith('up ') ? e.lines[e.lines.length - 1].slice(3) : e.message);
  }
}

export async function radioInfo(link) {
  const d = { mods: [] };
  for (const l of await cmd(link, 'info', 8000)) {
    const w = l.split(' ');
    if (w[0] === 'sys') for (const kv of w.slice(1)) {
      const i = kv.indexOf('='), k = kv.slice(0, i), v = kv.slice(i + 1);
      d[k] = k === 'build' ? v : parseInt(v, k === 'batt' ? 10 : 16);
    } else if (w[0] === 'mod') {
      d.mods.push({ at: parseInt(w[1], 16), id: parseInt(w[2], 16), size: parseInt(w[3], 16), crc: parseInt(w[4], 16), name: w.slice(5).join(' ') });
    }
  }
  if (!('sum' in d)) throw new Refused('this firmware has no patch updates');
  return d;
}

export const askRadio = (link, system, apps, label) => cmd(link, `ask ${system ? 1 : 0} ${hex(apps)} ${label}`);
export const radioState = async link => ((await cmd(link, 'state')).pop() || '').replace(/^up /, '');
export const bye = link => cmd(link, 'bye').catch(() => {});

// Waits for MENU on the radio. alive(): false stops the wait. -> 'go' | 'no' | 'gone'
export async function waitMenu(link, alive = () => true, ms = 120000) {
  const end = performance.now() + ms;
  while (alive() && performance.now() < end) {
    const s = await radioState(link);
    if (s === 'go' || s === 'no') return s;
    if (s === 'idle') return 'gone';
    await new Promise(r => setTimeout(r, 500));
  }
  return 'gone';
}

// Lines ahead of their answers; after a lost or damaged one, again from where the radio says.
function sendData(link, data, progress) {
  return link.exclusive(async () => {
    const q = []; let wake = null, off = 0, acked = 0, pending = [], quiet = 0;
    link.onReply = l => { q.push(l); if (wake) { wake(); wake = null; } };
    const recv = async ms => {
      if (!q.length) await new Promise(res => { const t = setTimeout(res, ms); wake = () => { clearTimeout(t); res(); }; });
      return q.shift();
    };
    const window = link.window || 2;
    try {
      while (acked < data.length) {
        while (off < data.length && pending.length < window) {
          const piece = data.subarray(off, off + CHUNK);
          await link.send(`up d ${hex(off)} ${b64(piece)}`);
          off += piece.length; pending.push(off);
        }
        const l = await recv(3000);
        if (l === 'ok') { if (pending.length) acked = pending.shift(); quiet = 0; progress(acked, data.length); }
        else if (l?.startsWith('up want ')) {
          while (await recv(300) !== undefined);   // the answers to what was sent after it
          off = acked = parseInt(l.slice(8), 16); pending = [];
        } else if (l?.startsWith('up ')) throw new Refused(l.slice(3));
        else if (l === undefined) {
          if (++quiet > 5) throw new Refused('the radio stopped answering');
          off = acked; pending = [];
        }
      }
    } finally { link.onReply = () => {}; }
  });
}

async function putModule(link, m, progress) {
  await cmd(link, `mod ${hex(m.at)} ${hex(m.size)} ${hex(m.crc)}`);
  await sendData(link, m.data, progress);
  await cmd(link, 'end', 15000);
}

async function putSystem(link, p, progress) {
  await cmd(link, 'sys ' + [p.data.length, p.crc, p.old, p.new, p.steps, p.kind, p.layout].map(hex).join(' '), 30000);
  await sendData(link, p.data, progress);
  await cmd(link, 'end', 60000);
}

// What differs between the radio (radioInfo) and an image.
export function compare(have, image) {
  const sys = systemOf(image);
  if (!sys) throw new Refused('this version is from before updates in parts');
  const h = headOf(sys);
  if (h.kind !== have.kind) throw new Refused('this build is for the other kind of radio (NRF or NRFB)');
  if (h.layout !== have.layout) throw new Refused('this version needs one full cable update');
  const mods = modulesOf(image), by = new Map(have.mods.map(m => [m.at, m]));
  return { sys, head: h, system: sectorSum(sys) !== have.sum, mods,
    changed: mods.filter(m => by.has(m.at) && by.get(m.at).id === m.id && by.get(m.at).crc !== m.crc),
    absent: mods.filter(m => !have.mods.some(x => x.id === m.id)) };
}

// After MENU: the system (a patch against old's bytes if they are what the radio runs) and these modules, then a restart.
export async function install(link, have, c, { system, mods, removes = [], old = null, log = () => {}, progress = () => {} }) {
  const api = system ? c.head.api : have.api;
  for (const m of mods)
    if (m.api >>> 16 !== api >>> 16 || (m.api & 0xFFFF) > (api & 0xFFFF)) throw new Refused(`${m.name} needs the newer system: update everything`);
  for (const m of removes) {
    log(`Deleting ${m.name}`);
    await cmd(link, 'rm ' + hex(m.at));
  }
  if (system) {
    const base = old && old.length === SYS_LEN && sectorSum(old) === have.sum ? old : null;
    const p = makePatch(base, c.sys, !base, have.sum);
    log(`Sending the system: ${p.data.length} bytes${base ? ' (only what changed)' : ''}`);
    await putSystem(link, p, progress);
  }
  for (const m of mods) {
    log(`Sending ${m.name}: ${m.size} bytes`);
    await putModule(link, m, progress);
  }
  await cmd(link, 'done');
}

// The commit a radio's build name is from ("v1.1.0", "v1.0.1-15-gce74105-dirty", "ce74105-web"), by the site's index.
export function commitOf(index, build) {
  const b = build.replace(/-(web|dirty)$/g, '').replace(/-(web|dirty)$/g, '');
  const rel = index.releases.find(r => r.tag === b);
  const m = /(?:^|-g)([0-9a-f]{7,40})$/.exec(b);
  const sha = rel ? rel.sha : m && m[1];
  return sha ? index.commits.find(c => c.sha.startsWith(sha)) || null : null;
}
