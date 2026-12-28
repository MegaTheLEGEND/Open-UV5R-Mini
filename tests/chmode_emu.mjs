// A channel with the mode of an app that is not in the radio, written by the Channels page (web/lib/cps.js): it plays FM, an
// app that has the number is not started in its place, and when the app is installed the channel is that mode.
//   make ufw ...; node tests/chmode_emu.mjs   (needs build/site and UV-5R-Mini-Apps)
import { spawn } from 'node:child_process';
import { createInterface } from 'node:readline';
import { LineLink } from '../web/lib/remote.js';
import { radioInfo, askRadio, waitMenu, install } from '../web/lib/updater.js';
import { forShelf } from '../web/lib/userapp.js';
import * as Cps from '../web/lib/cps.js';
import { readFileSync, writeFileSync } from 'node:fs';
import { withApp } from '../web/lib/ownbuild.js';
import { readConf, readSection, readOptions, putSetting } from '../web/lib/settings.js';
import { buildExtra, appCode } from './userbuild.mjs';
import { PYTHON, ISA } from './python.mjs';

let bad = 0;
const check = (ok, what) => { bad += !ok; console.log((ok ? 'ok    ' : 'FAIL  ') + what); return ok; };
class Emu extends LineLink {
  constructor(ext, more = []) {
    super();
    this.p = spawn(PYTHON, ['emu/boot_chain.py', '--isa', ISA, '--serve', '--lcd', '--bt', '--calib', ...more, ...(ext ? ['--ext', ext] : [])], { stdio: ['pipe', 'pipe', 'inherit'] });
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

const FILE = 'build/tmp/chmode_ext.bin';
const bins = {};
for (const n of ['nxdn', 'calc']) bins[n] = await buildExtra(n);
let r = new Emu(), have;
const restart = async () => { r.say('EXT ' + FILE); await r.cmd('ping'); r.end(); r = new Emu(FILE); have = await radioInfo(r); };
const put = async n => {
  have = await radioInfo(r);
  const m = forShelf(bins[n].data, have, bins[n].name, appCode(n));
  await askRadio(r, false, 1, 'TEST', []);
  check(await waitMenu(r) === 'go', 'MENU on the radio: ' + bins[n].name);
  const line = r.cmd.bind(r);
  r.cmd = async c => c === 'up done' ? [] : line(c);
  await install(r, have, null, { system: false, mods: [m] });
  r.cmd = line;
  await restart();
  return m.id;
};
const calc = await put('calc');
for (const x of await r.rows()) if (x.name === 'WATCH MODE') await putSetting(r, x.id, 1);
await r.wait(3000);                          // saved

// what the page writes: channel 1 with NXDN96, channel 2 with a number that is CALC's in this radio
const known = [{ app: 'NXDN', modes: ['NXDN48', 'NXDN96'] }], cp = Cps.blankCodeplug();
Cps.fitModes(cp, have.all, known);
const ch = Cps.newChannel({ rx: 44600625, tx: 0, name: 'DIGITAL' }), nx = cp.modes.find(m => m.name === 'NXDN96');
Cps.putMode(ch, nx); Cps.setChannel(cp, 0, ch);
Cps.putMode(ch, { id: calc, idx: 0 }); ch.name = 'OTHER'; ch.rx = 44601250; Cps.setChannel(cp, 1, ch);
check(!nx.have && nx.id === 125, 'NXDN is not in the radio: its kept number ' + nx.id);
r.say('EXT ' + FILE); await r.cmd('ping'); r.end();
const ext = new Uint8Array(readFileSync(FILE));
ext.set(cp.channels.subarray(0, 64), 0);
writeFileSync(FILE, ext);
r = new Emu(FILE);
have = await radioInfo(r);
await r.key('VM');
await r.wait(5000);
let s = await r.state();
if (!s.includes('446.006')) { await r.key('UP'); await r.wait(5000); s = await r.state(); }
check(s.includes('446.006') && s.includes('screen MAIN') && !s.includes('mode '), 'without the app the channel plays FM: ' + s);
const value = async () => (await r.rows()).find(x => x.name === 'MODULATION').value;
check(await value() === 'FM', 'MODULATION says FM');
await r.home();
await r.key('UP');
await r.wait(5000);
s = await r.state();
check(s.includes('446.01') && s.includes('screen MAIN') && !s.includes('mode ') && !s.includes('app '), 'the number of another app: that app is not started: ' + s);
const text = (await r.cmd('screen')).join('\n');   // it was said for the channel before; trying to start CALC would say DID NOT START
check(text.includes('|') && !text.includes('DID NOT START'), 'and not tried: ' + text.split('\n').pop());
await r.key('DOWN');
await r.wait(500);
check(await put('nxdn') === nx.id, 'the installer gives NXDN the number the channel has');
await r.wait(5000);
s = await r.state();
if (!s.includes('446.006')) { await r.key('UP'); await r.wait(5000); s = await r.state(); }
check(s.includes('446.006') && s.includes('mode NXDN96'), 'with the app the channel is NXDN96: ' + s);
r.end();
console.log(bad ? `chmode_emu: ${bad} FAILED` : 'chmode_emu: all passed');
process.exit(bad ? 1 : 0);
