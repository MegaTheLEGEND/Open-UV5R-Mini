// Issue 278: a scan that stops on a channel with an app's mode starts that mode, and going on ends it, in the built image in
// the emulator.
//   make ufw ...; node tests/scanmode_emu.mjs   (needs build/site and UV-5R-Mini-Apps)
import { spawn } from 'node:child_process';
import { createInterface } from 'node:readline';
import { LineLink } from '../web/lib/remote.js';
import { radioInfo, askRadio, waitMenu, install } from '../web/lib/updater.js';
import { forShelf } from '../web/lib/userapp.js';
import { withApp } from '../web/lib/ownbuild.js';
import { readConf, readSection, readOptions, putSetting } from '../web/lib/settings.js';
import { buildExtra, appCode } from './userbuild.mjs';
import { PYTHON, ISA } from './python.mjs';

let bad = 0;
const check = (ok, what) => { bad += !ok; console.log((ok ? 'ok    ' : 'FAIL  ') + what); return ok; };
class Emu extends LineLink {
  constructor(ext, more = []) {
    super();
    this.p = spawn(PYTHON, ['emu/boot_chain.py', '--isa', ISA, '--serve', '--bt', '--calib', ...more, ...(ext ? ['--ext', ext] : [])], { stdio: ['pipe', 'pipe', 'inherit'] });
    createInterface({ input: this.p.stdout }).on('line', l => {
      if (/OUTSIDE/.test(l)) check(false, l);
      else if (l !== '.' && l[0] !== '#') this.gotText(l + '\n');
    });
  }
  async write(b) { const t = new TextDecoder().decode(b).replace(/\r\n/, '\n'); this.p.stdin.write(t + '\n\n' + (t.startsWith('!up state') ? 'KEY 5\n' + '\n'.repeat(30) : '')); }
  cmd(c) { return super.cmd(c, 300000); }
  async state() { return (await this.cmd('state'))[0]; }
  async up() { return Number(/up_ms (\d+)/.exec(await this.state())[1]); }
  async wait(ms) { const t = await this.up(); while (await this.up() - t < ms) for (let i = 0; i < 20; i++) await this.cmd('ping'); }
  async key(k, ms = 70) { await this.cmd(`key ${k} ${ms}`); await this.wait(ms + 150); }
  async home() { for (let i = 0; i < 6 && !(await this.state()).includes('screen MAIN'); i++) await this.key('EXIT'); }
  async rows() { const out = []; for (const s of (await readConf(this)).sections) out.push(...await readSection(this, s.id)); return out; }
  async set(n, what) { const r = (await this.rows()).find(x => x.name === n), o = await readOptions(this, r); check(o.includes(what), `${n} offers ${what}: ${o.join(', ')}`); await putSetting(this, r.id, o.indexOf(what)); }
  async is(what, why, yes = true) { const s = await this.state(); check(s.includes(what) === yes, `${why}: ${s}`); }
  say(l) { this.p.stdin.write(l + '\n'); }
  end() { this.p.stdin.write('QUIT\n'); this.p.kill(); }
}

const bins = {};
for (const n of ['nxdn']) bins[n] = await buildExtra(n);
let r = new Emu();
let have = await radioInfo(r), now = have;
const mods = ['nxdn'].map(n => { const m = forShelf(bins[n].data, now, bins[n].name, appCode(n)); now = withApp(now, m); return m; });
await askRadio(r, false, mods.length, 'TEST', []);
check(await waitMenu(r) === 'go', 'MENU on the radio');
{
  const line = r.cmd.bind(r);
  r.cmd = async c => c === 'up done' ? [] : line(c);
  await install(r, have, null, { system: false, mods });
  r.cmd = line;
}
const restart = async (more) => { r.say('EXT build/tmp/scanmode_ext.bin'); await r.cmd('ping'); r.end(); r = new Emu('build/tmp/scanmode_ext.bin', more); have = await radioInfo(r); };
await restart();
check(have.ext.map(m => m.name).sort().join() === 'NXDN', 'the apps there: ' + have.ext.map(m => m.name));
for (const x of await r.rows()) if (x.name === 'WATCH MODE') await putSetting(r, x.id, 1);
await r.set('LAMP PRESS', 'SCAN');
for (const c of '446006') await r.key(c);   // a UHF frequency (446.00625 MHz, receive only here)
await r.wait(1700);
await r.home();
await r.set('SCAN MODE', 'CARRIER');
await r.set('MODULATION', 'NXDN48');
await r.wait(4000);
await r.is('mode NXDN48', 'the mode runs before the scan');
r.say('RX 0');
await r.key('LAMP');
await r.wait(1500);
await r.is('mode NXDN48', 'scanning: it does not run', false);
r.say('RX 1');
await r.wait(1500);
await r.is('mode NXDN48', 'stopped on a signal: it runs');
r.say('RX 0');
await r.wait(3500);
await r.is('mode NXDN48', 'gone, the scan goes on: it ends', false);
r.say('RX 1');
await r.wait(1500);
await r.is('mode NXDN48', 'the next stop: it runs again at once');
await r.wait(3000);
await r.is('mode NXDN48', 'and goes on while the call does');
await r.key('EXIT');
r.say('RX 0');
await r.wait(4000);
await r.is('mode NXDN48', 'the scan ended by hand: the mode as ever');
r.end();
console.log(bad ? `scanmode_emu: ${bad} FAILED` : 'scanmode_emu: all passed');
process.exit(bad ? 1 : 0);
