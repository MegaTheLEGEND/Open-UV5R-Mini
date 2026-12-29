// The digital voice apps (P25, DMR, NXDN, YSF, D-STAR, DPMR, M17) as modes of the main screen, in the built image in the
// emulator: each says in its header what it is (APP_MODE or APP_MODES), MODULATION offers it, it runs when chosen and stops
// for FM, with the wire volume kept by its app (wirevol.h).   node tests/dvmode_emu.mjs [--dir build/fw]   (needs build/site and UV-5R-Mini-Apps)
import { spawn } from 'node:child_process';
import { createInterface } from 'node:readline';
import { mkdirSync } from 'node:fs';
import { LineLink } from '../web/lib/remote.js';
import { readConf, readSection, readOptions, putSetting } from '../web/lib/settings.js';
import { modeOf, modesOf } from '../web/lib/userapp.js';
import { appCode, appNames, buildExtra, extImage } from './userbuild.mjs';
import { PYTHON, ISA } from './python.mjs';

const di = process.argv.indexOf('--dir'), DIR = di > 0 ? process.argv[di + 1] : 'build/fw';   // another system: an older one, say
let bad = 0;
const check = (ok, what) => { bad += !ok; console.log((ok ? 'ok    ' : 'FAIL  ') + what); };
class Emu extends LineLink {
  constructor(ext) {
    super();
    this.p = spawn(PYTHON, ['emu/boot_chain.py', '--isa', ISA, '--dir', DIR, '--serve', '--bt', '--calib', '--ext', ext], { stdio: ['pipe', 'pipe', 'inherit'] });
    createInterface({ input: this.p.stdout }).on('line', l => {
      if (/OUTSIDE/.test(l)) check(false, l);
      else if (l !== '.' && l[0] !== '#') this.gotText(l + '\n');
    });
  }
  async write(b) { this.p.stdin.write(new TextDecoder().decode(b).replace(/\r\n/, '\n') + '\n\n'); }
  cmd(c) { return super.cmd(c, 300000); }
  async state() { return (await this.cmd('state'))[0]; }
  async up() { return Number(/up_ms (\d+)/.exec(await this.state())[1]); }
  async wait(ms) { const t = await this.up(); while (await this.up() - t < ms) for (let i = 0; i < 30; i++) await this.cmd('ping'); }
  async key(k) { await this.cmd(`key ${k} 70`); await this.wait(270); }
  async row(name) {
    for (const s of (await readConf(this)).sections) { const r = (await readSection(this, s.id)).find(x => x.name === name); if (r) return r; }
    return null;
  }
  end() { this.p.stdin.write('QUIT\n'); this.p.kill(); }
}

const names = ['p25', 'dmr', 'nxdn', 'ysf', 'dstar', 'dpmr', 'm17'].filter(n => appNames().includes(n)), mods = [], modes = [];
for (const n of names) {
  const code = appCode(n), b = await buildExtra(n);
  check(modeOf(code), `${b.name}: says it is a mode`);
  modes.push(...(modesOf(code) || [b.name]));
  mods.push(b);
}
mkdirSync('build/tmp', { recursive: true });
const r = new Emu(extImage(mods, `build/tmp/dvmode_ext_${process.pid}.bin`, null, true));
for (const k of '446006') await r.key(k);             // 446.00625 MHz, receive only here
await r.wait(1700);
// the wire's volume (wirevol.h): set in the P25 app with key 8, kept when it is left, and P25 as a mode starts with it
const wire = async () => { const a = (await r.cmd('bk 48')).join(' '); return /\b(b[0-9a-f]{3})\b/i.exec(a)?.[1].toUpperCase() ?? a; };
if (mods.some(m => m.name === 'P25')) {
  const lamp = await r.row('LAMP PRESS');
  await putSetting(r, lamp.id, (await readOptions(r, lamp)).indexOf('P25'));
  await r.key('LAMP'); await r.wait(600);
  await r.key('MENU'); await r.wait(400);
  const was = await wire();
  await r.key('8'); await r.key('8');
  const now = await wire();
  check(was === 'B3B0' && now === 'B3B7', `P25: key 8 twice, the chip's level ${was} -> ${now}`);
  await r.key('EXIT'); await r.key('EXIT'); await r.wait(600);
  check(/screen MAIN/.test(await r.state()), 'P25 is left');
}
const row = await r.row('MODULATION'), list = await readOptions(r, row);
check(modes.every(m => list.includes(m)), `MODULATION offers ${modes.join(', ')} (${list.join(', ')})`);
for (const m of modes) {
  if (!list.includes(m)) continue;
  await putSetting(r, row.id, list.indexOf(m));
  await r.wait(3500);
  const s = await r.state();
  check(s.includes('mode ' + m), `${m} runs as the main screen's mode: ${s}`);
  const w = await wire();
  check(w === (m === 'P25' ? 'B3B7' : 'B3B0'), `${m}: the wire's level is ${w}, ${m === 'P25' ? 'as set in the app' : 'its own'}`);
}
await putSetting(r, row.id, list.indexOf('FM'));
await r.wait(1500);
const s = await r.state();
check(!modes.some(m => s.includes('mode ' + m)), `FM: the last one stops: ${s}`);
r.end();
console.log(bad ? bad + ' FAILED' : 'dvmode_emu: all passed');
process.exit(bad ? 1 : 0);
