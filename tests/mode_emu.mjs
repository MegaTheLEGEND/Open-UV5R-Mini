// Modes of apps (MOD_F_MODE, app.c mode_tick) in the built image in the emulator: NXDN put in the external flash, its NXDN48
// chosen in MODULATION, runs on the main screen; it stops for another app and comes back; FM again stops it; it is kept over a
// restart. Its second mode (APP_MODES), NXDN96, is offered and runs too, and is kept on a channel.
// APRS (an app of the apps repo since 1.0.18) the same way.
//   make ufw ...; node tests/mode_emu.mjs   (needs build/site and UV-5R-Mini-Apps)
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
      else if (l.startsWith('#read ')) this.got = l.split(' ')[2];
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
  async flag() { this.got = '?'; this.say('READ s_light_on 1'); await this.cmd('ping'); await this.cmd('ping'); return this.got; }
  async lit() { return await this.flag() === this.onValue; }   // the compiler may keep the flag inverted: learned from a key
  end() { this.p.stdin.write('QUIT\n'); this.p.kill(); }
}

const bins = {};
for (const n of ['nxdn', 'calc', 'aprs']) bins[n] = await buildExtra(n);
let r = new Emu();
let have = await radioInfo(r), now = have;
const mods = ['nxdn', 'calc', 'aprs'].map(n => { const m = forShelf(bins[n].data, now, bins[n].name, appCode(n)); now = withApp(now, m); return m; });
await askRadio(r, false, mods.length, 'TEST', []);
check(await waitMenu(r) === 'go', 'MENU on the radio');
{
  const line = r.cmd.bind(r);
  r.cmd = async c => c === 'up done' ? [] : line(c);
  await install(r, have, null, { system: false, mods });
  r.cmd = line;
}
const restart = async (more) => { r.say('EXT build/tmp/mode_ext.bin'); await r.cmd('ping'); r.end(); r = new Emu('build/tmp/mode_ext.bin', more); have = await radioInfo(r); };
await restart();
check(have.ext.map(m => m.name).sort().join() === 'APRS,CALC,NXDN', 'the apps there: ' + have.ext.map(m => m.name));
for (const x of await r.rows()) if (x.name === 'WATCH MODE') await putSetting(r, x.id, 1);
await r.set('LAMP PRESS', 'CALC');
for (const c of '446006') await r.key(c);   // a UHF frequency (446.00625 MHz, receive only here)
await r.wait(1700);                         // three decimals finish after a pause (more could follow)
await r.home();
// the receive filters (REG_2B bits 8-10): the voice modes switch them off, and FM needs them again after the mode
const filters = async () => parseInt((await r.cmd('bk 2b'))[0].split('=')[1], 16) & 0x700, before = await filters();
await r.set('MODULATION', 'NXDN48');
await r.wait(4000);
await r.is('mode NXDN48', 'runs as the main screen\'s mode');
check(before !== 0x700 && await filters() === 0x700, 'the mode has the receive filters off');
await r.key('LAMP');
await r.wait(1500);
await r.is('app CALC', 'another app opens');
await r.is('mode NXDN48', 'the mode stops for it', false);
check(await filters() === before, 'the receive filters are back as they were');
await r.home();
await r.wait(4500);
await r.is('mode NXDN48', 'back on the main screen: the mode again');
await restart();
await r.wait(5000);
await r.is('mode NXDN48', 'kept over a restart');
// BLUETOOTH ON. On a radio its heap took the mode's malloc and was too small: "MODE DID NOT START" (Sean). This emulator's
// Bluetooth is a stand-in with no heap of its own, so here it only shows the mode still starts with the setting on.
await r.set('BLUETOOTH', 'ON');
await r.wait(3000);
await r.set('MODULATION', 'FM');
await r.wait(1500);
await r.set('MODULATION', 'NXDN48');
await r.wait(4500);
await r.is('mode NXDN48', 'with BLUETOOTH ON set, the mode starts');
await r.set('BLUETOOTH', 'OFF');
await r.set('MODULATION', 'NXDN96');           // the app's second mode (APP_MODES)
await r.wait(4500);
await r.is('mode NXDN96', 'the app\'s second mode runs');
await r.is('mode NXDN48', 'and not the first', false);
await restart();
await r.wait(5000);
await r.is('mode NXDN96', 'the second mode kept over a restart');
// safe mode (EXIT held at power-on): no app mode starts, and it can be turned off there (issue 186)
await restart(['--exit']);
await r.wait(5000);
await r.is('mode NXDN', 'safe mode: the mode does not start', false);
await r.set('MODULATION', 'FM');
await r.wait(1500);
await restart();
await r.wait(5000);
await r.is('mode NXDN', 'FM set in safe mode is kept', false);
await r.set('MODULATION', 'NXDN96');
await r.wait(4500);
await r.is('mode NXDN96', 'and the mode can be set again');
await r.set('MODULATION', 'FM');
await r.wait(1500);
await r.is('mode NXDN', 'FM again: it stops', false);
check(await filters() === before, 'and FM has the receive filters it had');
await r.set('MODULATION', 'APRS');           // APRS, installed from the apps repo (built into the image until 1.0.17)
await r.wait(4000);
await r.is('mode APRS', 'APRS runs as the main screen\'s mode');
await r.key('LAMP');
await r.wait(1500);
await r.is('mode APRS', 'it stops for another app', false);
await r.home();
await r.wait(4500);
await r.is('mode APRS', 'and comes back');
await r.set('WATCH MODE', 'DUAL WATCH');               // the side with a mode keeps the receiver (Sean: no voice with it on)
await r.wait(4500);
await r.is('mode APRS', 'with dual watch on, the mode still runs');
await r.set('WATCH MODE', 'SINGLE WATCH');
await r.set('MODULATION', 'FM');
await r.wait(1500);
await r.is('mode APRS', 'FM again: APRS stops', false);
// dual watch with the mode on the side not selected: a signal there (here 446.10000, B) goes to that side and starts
// the mode; 5 s of quiet go back. RX f: a signal on f alone.
await r.key('AB', 900);
await r.home();
for (const c of '446100') await r.key(c);
await r.wait(1700);
await r.home();
await r.set('MODULATION', 'APRS');
await r.wait(2000);
await r.key('AB', 900);
await r.home();
await r.set('WATCH MODE', 'DUAL WATCH');
await r.wait(3000);
await r.is('mode APRS', 'quiet: the plain side, no mode', false);
r.say('RX 44610000');
await r.wait(5000);
await r.is('mode APRS', 'a signal on the other side: its mode runs');
await r.is('freq 446.100', 'on that side');
r.say('RX 0');
await r.wait(8000);
await r.is('mode APRS', 'quiet again: back', false);
await r.is('freq 145.520', 'on the selected side');
r.say('RX 44610000');
await r.wait(5000);
r.say('RX 0');
await r.key('UP');
await r.wait(8000);
await r.is('freq 446.1', 'a key there keeps the radio on that side');
await r.set('WATCH MODE', 'SINGLE WATCH');
// NXDN opened as an app: MENU listens until MENU again (it was 10 s with the radio held). This emulator shows no app's text, so
// here only that it keeps going: the radio answers and the app stays open through it, and EXIT leaves.
await r.set('LAMP PRESS', 'NXDN');
await r.key('LAMP');
await r.wait(1500);
await r.is('app NXDN', 'NXDN opens as an app');
await r.key('MENU');
await r.wait(12000);
await r.is('app NXDN', 'MENU: listening, 12 s on the radio still answers');
await r.key('UP');
await r.wait(1500);
await r.is('freq 145.520 ', 'UP tunes a step meanwhile', false);
await r.key('MENU');
await r.wait(1000);
await r.key('EXIT');
await r.wait(1500);
await r.is('screen MAIN', 'MENU stops, EXIT leaves');
await r.home();
// dual watch from a digital voice side: the other side is still watched. The mode waits while it is looked at (the receive
// filters are FM's then) and goes on after; with both sides digital, a signal on the other one goes there and back.
const own = /freq ([0-9.]+)/.exec(await r.state())[1];
await r.set('MODULATION', 'NXDN48');
await r.wait(4500);
await r.set('WATCH MODE', 'DUAL WATCH');
await r.wait(3000);
await r.is('mode NXDN48', 'dual watch on a voice side: the mode runs');
const seen = new Set();
for (let i = 0; i < 40; i++) { seen.add(await filters()); await r.wait(70 + i % 3 * 30); }
check(seen.has(0x700) && seen.has(before), 'and the other side is looked at in turn: filters seen ' + [...seen].map(x => x.toString(16)));
r.say('RX 14552000');
await r.wait(2500);
await r.is('freq 145.520', 'a signal on the FM side: the radio goes to it');
check(await filters() === before, 'with FM\'s receive filters');
r.say('RX 0');
await r.wait(5000);
r.say(`RX ${Math.round(own * 1e5)}`);
await r.wait(2000);
await r.is('freq ' + own, 'a signal on the digital side keeps it');
await r.is('mode NXDN48', 'with its mode');
check(await filters() === 0x700, 'and the mode\'s receive filters');
r.say('RX 0');
await r.key('AB', 900);
await r.home();
await r.set('MODULATION', 'NXDN96');
await r.wait(4500);
await r.is('mode NXDN96', 'the other side digital too');
r.say(`RX ${Math.round(own * 1e5)}`);
await r.wait(4000);
await r.is('mode NXDN48', 'a signal on the first: its mode runs');
r.say('RX 0');
await r.wait(9000);
await r.is('mode NXDN96', 'quiet: back');
r.say(`RX ${Math.round(own * 1e5)}`);
await r.wait(4000);
r.say('RX 0');
await r.wait(1000);
r.say('RX 14552000');                        // home again while still visiting: the visit ends, none the other way
await r.wait(4000);
await r.is('mode NXDN96', 'a signal at home ends the visit');
r.say('RX 0');
await r.wait(9000);
let home = 0;                                // (the state shows the other side while dual watch looks at it)
for (let i = 0; i < 20; i++) { home += (await r.state()).includes('freq 145.520'); await r.wait(70 + i % 3 * 30); }
check(home > 8, `and the radio stays at home: ${home} of 20 looks`);
// a digital signal is strength without the chip's squelch (it sounds like noise to it): from an FM side it still goes over
await r.set('MODULATION', 'FM');
await r.wait(2000);
r.say(`RSSI ${Math.round(own * 1e5)}`);
await r.wait(3000);
await r.is('mode NXDN48', 'strength alone on the digital side: the radio goes to it');
let there = 0;
for (let i = 0; i < 20; i++) { there += (await r.state()).includes('freq ' + own); await r.wait(70 + i % 3 * 30); }
check(there === 20, `and stays for the whole call: ${there} of 20 looks`);
r.say('RSSI 0');
await r.wait(9000);
await r.is('mode NXDN48', 'gone: back to the FM side', false);
// the same with battery save on and the radio idle long enough for the receiver to take turns with sleeping
await r.set('BAT SAVE', '1:4');
await r.wait(30000);
r.say(`RSSI ${Math.round(own * 1e5)}`);
await r.wait(3000);
await r.is('mode NXDN48', 'under battery save too: a signal that began while the radio was saving');
r.say('RSSI 0');
await r.wait(9000);
// the screen for a call on the selected digital side: on as it starts, off after 10 s of it, back with a key
await r.set('BAT SAVE', 'OFF');
await r.set('BACKLIGHT', '30S');
await r.key('AB', 900);
await r.home();
await r.key('UP'); await r.key('DOWN');
r.onValue = await r.flag();
await r.wait(32000);
check(!await r.lit(), 'quiet long enough: the screen is off');
r.say(`RSSI ${Math.round(own * 1e5)}`);
await r.wait(1500);
check(await r.lit(), 'a digital call lights the screen');
await r.wait(12000);
check(!await r.lit(), 'and it goes off after 10 s of the call');
await r.key('UP');
check(await r.lit(), 'a key lights it again during the call');
r.say('RSSI 0');
await r.wait(2000);
r.end();
console.log(bad ? bad + ' FAILED' : 'mode_emu: all passed');
process.exit(bad ? 1 : 0);
