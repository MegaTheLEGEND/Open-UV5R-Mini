// The web page's updater (web/lib/updater.js over lib/remote.js's line protocol) against the real updater on the PC
// (tests/updater_host.c), over a link that loses and damages lines. Run by tests/updater_host.py.
import { spawn } from 'node:child_process';
import { readFileSync } from 'node:fs';
import { createInterface } from 'node:readline';
import { LineLink } from '../web/lib/remote.js';
import { radioInfo, askRadio, waitMenu, compare, install, commitOf } from '../web/lib/updater.js';
import { shelf } from '../web/lib/market.js';
import { systemOf, modulesOf } from '../web/lib/patch.js';
import { cfgCode, cfgSwitches } from '../web/lib/cfg.js';
import { buildName } from '../web/lib/versions.js';

const [, , exe, image, out, next] = process.argv;
const p = spawn(exe, [image, out]);
const lines = createInterface({ input: p.stdout });
let ready; const started = new Promise(r => { ready = r; });
let n = 0, restarted = false;

class Link extends LineLink {
  async write(b) {
    if (this.dead) { if (dead++ % 2) throw new Error('no reply'); return; }
    if (this.ble && n % 8 === 4 && n !== cut) { cut = n; this.dead = true; cuts++; return; }   // the link stops
    let l = new TextDecoder().decode(b).trim();
    p.stdin.write('TICK 20\n');
    if (l.startsWith('!up d')) { n++; if (n === 5) return; if (n === 9) l = l.slice(0, 40) + '~' + l.slice(41); if (n % 10 === 2) l = l.slice(0, 50) + l.slice(51); if (n % 10 === 7) l = l.slice(0, 60) + (l[60] === 'A' ? 'B' : 'A') + l.slice(61); }
    if (l.startsWith('!up d ')) most = Math.max(most, ++flying);
    p.stdin.write(l + '\n');
    if (l.startsWith('!up state')) p.stdin.write('KEY MENU\n');
    if (l.startsWith('!up done')) p.stdin.write('TICK 1500\n');
  }
}
const link = new Link();
link.ble = !!process.env.UPD_BLE;             // Bluetooth: several lines on their way
if (link.ble) link.revive = async () => { link.dead = false; revived++; };
let cut = 0, cuts = 0, dead = 0, revived = 0, flying = 0, most = 0;
lines.on('line', l => { l = l.trim(); if (l === 'READY') ready(); else if (l === 'RESTART') restarted = true; else if (l[0] === '@') { if (l[1] !== 'u') flying = Math.max(0, flying - 1); link.gotText(l + '\r\n'); } else if (l.startsWith('BAD')) { console.log(l); process.exit(1); } });
await started;
const have = await radioInfo(link), img = readFileSync(next);
const c = compare(have, new Uint8Array(img));
if (!c.system || c.changed.length !== 1 || c.absent.length) throw new Error('compare: ' + c.system + ' ' + c.changed.map(m => m.name));
// the shelf: the same apps with and without a radio
const all = modulesOf(new Uint8Array(img)), ver = { apps: all };
const st = l => Object.fromEntries(l.map(x => [x.name, x.state]));
const bare = st(shelf(ver, null)), full = st(shelf(ver, have));
if (Object.keys(bare).length !== all.length || bare['SYSTEM INFO'] !== 'available' || bare['FM RADIO'] !== 'available') throw new Error('shelf without a radio');
// another build of the same version is no update; a higher number is; without numbers the bytes count, unless the system is as new
if (have.mods.some(m => !(m.ver >= 0x100))) throw new Error('the radio lists the versions');
if (full['SYSTEM INFO'] !== 'builtin') throw new Error('same version, other bytes');
const up = all.map(m => m.name === 'SYSTEM INFO' ? { ...m, ver: m.ver + 1 } : m);
if (st(shelf({ apps: up }, have))['SYSTEM INFO'] !== 'update') throw new Error('a newer version');
const only = mods => ({ ...have, mods, all: [...mods, ...have.ext] }), bareMods = only(have.mods.map(m => ({ ...m, ver: 0 })));
if (st(shelf(ver, bareMods))['SYSTEM INFO'] !== 'update' || st(shelf(ver, bareMods, true))['SYSTEM INFO'] !== 'builtin') throw new Error('apps from before versions');
if (full.WEATHER !== 'builtin') throw new Error('shelf with a radio ' + JSON.stringify(full));
const part = st(shelf({ apps: all.filter(m => m.name !== 'WEATHER') }, only(have.mods.filter(m => m.name !== 'SYSTEM INFO'))));
if (part['SYSTEM INFO'] !== 'available' || part.WEATHER !== 'unknown') throw new Error('shelf, other apps');
if (st(shelf({ apps: all.map(m => ({ ...m, api: have.api + 1, ver: m.ver + 1 })) }, have))['SYSTEM INFO'] !== 'old') throw new Error('shelf, newer apps');
let refused = '';
try { await install(link, have, c, { system: false, mods: c.changed }); } catch (e) { refused = e.message; }
if (!refused.includes('ask first')) throw new Error('went without MENU: ' + refused);
await askRadio(link, true, 1, 'TEST', ['A line of what is new that takes more than one row of the screen', 'Two']);
if (await waitMenu(link) !== 'go') throw new Error('no go');
await install(link, have, c, { system: true, mods: c.changed, old: systemOf(new Uint8Array(readFileSync(image))), log: s => console.log('  ' + s) });
await new Promise(r => setTimeout(r, 500));
if (!restarted) throw new Error('no restart');
if (have.ahead !== 3 || (link.ble ? most < 2 : most > 1)) throw new Error(`lines on their way: ${most}`);
const ix = { releases: [{ tag: 'v1.1.0', sha: 'aaaa' + '0'.repeat(36) }], commits: [{ sha: 'aaaa' + '0'.repeat(36) }, { sha: 'ce74105' + '1'.repeat(33) }] };
for (const [b, want] of [['v1.1.0-web', 'aaaa'], ['v1.1.0-web-4f2a9c1d', 'aaaa'], ['v1.1.0-web-4f2a9c1d-c5a01', 'aaaa'],
  ['ce74105-web-c5a01', 'ce74'], ['ce74105-c5a01', 'ce74'], ['ce74105-dirty', 'ce74'],
  ['v1.0.1-15-gce74105-dirty-c5a01', 'ce74'], ['dev', undefined]])
  if (commitOf(ix, b)?.sha.slice(0, 4) !== want) throw new Error('commitOf ' + b);
// the switches in the build name: the page encodes and decodes them, and the name stays inside .syshead.build (40 bytes)
const feats = [{ name: 'ENABLE_A', default: 0 }, { name: 'ENABLE_B', default: 1 }, { name: 'REGION', default: 0, values: {} }];
if (cfgCode(feats, { ENABLE_A: 1, REGION: 3 }) !== 'f') throw new Error('cfgCode');
const back = cfgSwitches(feats, 'f');
if (!back || back.ENABLE_A !== 1 || back.ENABLE_B !== 1 || back.REGION !== 3) throw new Error('cfgSwitches');
{ const f = [{ name: 'ENABLE_A', default: 1 }, { name: 'UI_LANGUAGE', default: 0, values: {} }];
  for (let v = 0; v < 8; v++) if (cfgSwitches(f, cfgCode(f, { UI_LANGUAGE: v })).UI_LANGUAGE !== v) throw new Error('UI_LANGUAGE ' + v);
  f[1].bits = 4;
  for (let v = 0; v < 16; v++) if (cfgSwitches(f, cfgCode(f, { ENABLE_A: 0, UI_LANGUAGE: v })).UI_LANGUAGE !== v) throw new Error('UI_LANGUAGE, 4 bits: ' + v); }
if (cfgSwitches(feats, '1f')) throw new Error('cfgSwitches took a code wider than the switches');
const nm = buildName({ toolchain: '9269a36c', releases: [] }, { sha: 'ce74105' + '1'.repeat(33) }, '5a01');
if (nm !== 'ce74105-web-9269a36c-c5a01') throw new Error('buildName ' + nm);
if (nm.length > 39) throw new Error('build name too long: ' + nm);
p.stdin.write('QUIT\n');
await new Promise(r => p.on('exit', r));
if (link.ble && (!cuts || revived !== cuts)) throw new Error(`the link stopped ${cuts} times, revived ${revived}`);
console.log('  web updater: ok' + (cuts ? `, the link stopped ${cuts} times` : ''));
