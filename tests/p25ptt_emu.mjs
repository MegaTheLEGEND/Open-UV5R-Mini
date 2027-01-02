// PTT on a channel whose MODULATION is a mode app with ptt_stays (P25) opens the app, and the held PTT goes on into its
// transmission (app.c ptt_mode_open). In the built image in the emulator, with the app from UV5R_APPS (folder p25).
//   make ufw ...; UV5R_APPS=... node tests/p25ptt_emu.mjs   (needs build/site)   SHOTS=dir: the app's screens as raw files
import { spawn } from 'node:child_process';
import { readFileSync, writeFileSync } from 'node:fs';
import { createInterface } from 'node:readline';
import { LineLink } from '../web/lib/remote.js';
import { radioInfo, askRadio, waitMenu, install } from '../web/lib/updater.js';
import { forShelf } from '../web/lib/userapp.js';
import { withApp } from '../web/lib/ownbuild.js';
import { readConf, readSection, readOptions, putSetting } from '../web/lib/settings.js';
import { buildExtra, appCode } from './userbuild.mjs';
import { PYTHON, ISA } from './python.mjs';

let bad = 0, lcd = '';
const tones = [];                                 // register writes: '30 C3FE' is this app's transmission
const check = (ok, what) => {  bad += !ok; console.log((ok ? 'ok    ' : 'FAIL  ') + what); return ok; };
class Emu extends LineLink {
  constructor(ext) {
    super();
    this.p = spawn(PYTHON, ['emu/boot_chain.py', '--isa', ISA, '--serve', '--lcd', '--calib', '--tones', ...(ext ? ['--ext', ext] : [])], { stdio: ['pipe', 'pipe', 'inherit'] });
    createInterface({ input: this.p.stdout }).on('line', l => {
      if (l.startsWith('#lcd')) { const h = l.split(' ').pop(); if (h !== 'same') lcd = h; this.got?.(); this.got = 0; }
      else if (l.startsWith('#tone ')) tones.push(l.split(' ').slice(2).join(' '));
      else if (/OUTSIDE/.test(l)) check(false, l);
      else if (l.startsWith('#read ')) this.rd = l.split(' ')[2];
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
  async set(n, what) { const r = (await this.rows()).find(x => x.name === n), o = await readOptions(this, r); check(o.includes(what), `${n} offers ${what}`); await putSetting(this, r.id, o.indexOf(what)); await this.wait(300); }
  async is(what, why, yes = true) { const s = await this.state(); check(s.includes(what) === yes, `${why}: ${s}`); }
  async shot(name) {
    if (!process.env.SHOTS) return;
    await new Promise(done => { this.got = done; this.p.stdin.write('LCD\n'); });
    writeFileSync(`${process.env.SHOTS}/${name}.hex`, lcd);
  }
  line(l) { this.p.stdin.write(l + '\n'); }
  async flag() { this.rd = '?'; this.line('READ s_light_on 1'); await this.cmd('ping'); await this.cmd('ping'); return this.rd; }
  end() { this.p.stdin.write('QUIT\n'); this.p.kill(); }
}

// The published P25 only receives: this needs an app folder p25 that talks (USER_APP_FULL with ptt_stays and busy).
const talks = (() => { try { return /USER_APP_FULL\([^;]*?false,\s*true[\s\S]*?own_rx\)/.test(readFileSync(`${process.env.UV5R_APPS || '../UV-5R-Mini-Apps'}/p25/p25.c`, 'utf8')); } catch { return false; } })();
if (!talks) {
  console.log('p25ptt_emu: skipped (no talking p25 app in UV5R_APPS)');
  process.exit(0);
}
const bin = await buildExtra('p25');
let r = new Emu();
let have = await radioInfo(r);
const mod = forShelf(bin.data, have, bin.name, appCode('p25'));
await askRadio(r, false, 1, 'TEST', []);
check(await waitMenu(r) === 'go', 'MENU on the radio');
{
  const line = r.cmd.bind(r);
  r.cmd = async c => c === 'up done' ? [] : line(c);
  await install(r, have, null, { system: false, mods: [mod] });
  r.cmd = line;
}
r.line('EXT build/tmp/p25ptt_ext.bin'); await r.cmd('ping'); r.end();
r = new Emu('build/tmp/p25ptt_ext.bin'); await radioInfo(r);
for (const c of '145500') await r.key(c);
await r.wait(1700);
await r.home();
await r.set('MODULATION', bin.name);
await r.wait(4000);
await r.is('mode ' + bin.name.replace(/ /g, '_'), 'listens on the main screen');
await r.shot('main');
// a tap: the app opens and nothing is sent
r.line('PTT a 250');
await r.wait(2500);
const app = 'app ' + bin.name.replace(/ /g, '_');
await r.is(app, 'a PTT tap opens the app');
check(!tones.some(t => t === '30 C1FE' || t === '30 C3FE'), 'a tap sends nothing, FM or P25');
await r.shot('home');
await r.key('MENU'); await r.wait(600); await r.shot('settings');
await r.key('EXIT'); await r.key('1'); await r.wait(600); await r.shot('groups');
await r.key('EXIT'); await r.key('2'); await r.wait(600); await r.shot('calls');
await r.key('EXIT');
await r.key('EXIT'); await r.wait(2500);
await r.is('screen MAIN', 'EXIT leaves');
await r.is('mode ' + bin.name.replace(/ /g, '_'), 'and the mode listens again');
// an app PTT opened closes by itself after 10 s of quiet; from a key or the menu it stays
r.line('PTT a 250');
await r.wait(3000);
await r.is(app, 'opened by PTT again');
await r.wait(9000);
await r.is('screen MAIN', 'and closed by itself after 10 s of quiet');
await r.set('LAMP PRESS', bin.name);
await r.key('LAMP');
await r.wait(13000);
await r.is(app, 'opened from a key: it stays');
// PTT in an app with the screen dark lights it (the compiler may keep the flag inverted: "on" is learned after a key)
await r.key('EXIT'); await r.home();
await r.set('BACKLIGHT', '30S');
await r.key('LAMP');
const on = await r.flag();
await r.wait(36000);
check(await r.flag() !== on, 'the app open and quiet: the screen is off');
r.line('PTT a 3000');
await r.wait(6000);
check(await r.flag() === on, 'PTT in the app lights the screen');
await r.key('EXIT'); await r.wait(2500);
// PTT A with the other side selected: the selection comes back
await r.key('AB', 900);
await r.home();
for (const c of '446100') await r.key(c);
await r.wait(1700);
await r.home();
await r.set('WATCH MODE', 'SINGLE WATCH');
await r.is('freq 446.100', 'the other side selected');
r.line('PTT a 250');
await r.wait(3000);
await r.is('freq 145.500', 'PTT A opens side A\'s app');
await r.wait(10000);
await r.is('freq 446.100', 'closed: the selected side is back');
r.line('PTT a 250');
await r.wait(3000);
await r.key('EXIT'); await r.wait(2500);
await r.is('freq 446.100', 'closed by the user: the selected side is back too');
await r.key('AB', 900);
await r.home();
// on an FM channel PTT is still the radio's own
await r.set('MODULATION', 'FM');
await r.wait(1500);
r.line('PTT a 600');
await r.wait(1500);
await r.is('app ', 'FM: PTT opens nothing', false);
// held: the app opens and goes straight on into its transmission. Last, and watched by the radio chip's writes alone:
// the emulator has no microphone timer, so the send never ends and the link is not read again
await r.set('MODULATION', bin.name);
await r.wait(4000);
tones.length = 0;
r.line('PTT a 8000');
for (let t = Date.now(); !tones.includes('30 C3FE') && Date.now() - t < 120000;) {
  r.p.stdin.write('\n'.repeat(50));
  await new Promise(done => setTimeout(done, 200));
}
check(tones.includes('30 C3FE'), 'PTT held on a P25 channel opens the app and it transmits P25');
console.log('writes:', tones.join(', '));
// the app itself switches the chip's transmit side off and on to start its tone (71 0000, 30 0000, 30 C1FE): not a key-up
const keyed = tones.filter((t, i) => t === '30 C1FE' && tones[i - 2] !== '71 0000').length;
check(keyed === 1, 'keyed once, by the app: no FM transmission before it');
r.p.kill();

console.log(bad ? bad + ' FAILED' : 'p25ptt_emu: all passed');
process.exit(bad ? 1 : 0);
