// Requests from the issues in the built image in the emulator: both PTTs on the side shown in SINGLE VFO (57, 244), the
// transmit frequency of a VFO with an offset (237, 246), the first key in the dark (162) and TONE SCAN on a key (146, 240).
//   node tests/requests_emu.mjs
import { spawn } from 'node:child_process';
import { createInterface } from 'node:readline';
import { LineLink } from '../web/lib/remote.js';
import { readConf, readSection, readOptions, putSetting } from '../web/lib/settings.js';
import { PYTHON, ISA } from './python.mjs';

let bad = 0;
const check = (ok, what) => { bad += !ok; console.log((ok ? 'ok    ' : 'FAIL  ') + what); };

class Emu extends LineLink {
  constructor() {
    super();
    this.regs = [];
    this.p = spawn(PYTHON, ['emu/boot_chain.py', '--isa', ISA, '--serve', '--calib', '--tones'], { stdio: ['pipe', 'pipe', 'inherit'] });
    createInterface({ input: this.p.stdout }).on('line', l => {
      if (l.startsWith('#tone ')) this.regs.push(l.split(' ').slice(2));
      else if (l !== '.' && l[0] !== '#') this.gotText(l + '\n');
    });
  }
  async write(b) { this.p.stdin.write(new TextDecoder().decode(b).replace(/\r\n/, '\n') + '\n\n'); }
  cmd(c) { return super.cmd(c, 300000); }
  async state() { return (await this.cmd('state'))[0]; }
  async up() { return Number(/up_ms (\d+)/.exec(await this.state())[1]); }
  async wait(ms) { const t = await this.up(); while (await this.up() - t < ms) for (let i = 0; i < 20; i++) await this.cmd('ping'); }
  async key(k, ms = 70) { await this.cmd(`key ${k} ${ms}`); await this.wait(ms + 200); }
  async type(t) { for (const k of t) await this.key(k); await this.wait(1800); }
  async set(name, what) {
    for (const sec of (await readConf(this)).sections) {
      const r = (await readSection(this, sec.id)).find(x => x.name === name);
      if (!r) continue;
      const n = typeof what === 'number' ? what : (await readOptions(this, r)).indexOf(what);
      const got = await putSetting(this, r.id, n);
      check(typeof what === 'number' || got.value === what, `${name}: ${got.value}`);
      return;
    }
    check(false, `${name}: no such setting`);
  }
  // the frequency the chip had when it was switched to transmit, in MHz; 0: it was not
  async ptt(side) {
    this.regs.length = 0;
    this.p.stdin.write(`PTT ${side} 500\n`);
    await this.wait(1500);
    let lo = 0, hi = 0, f = 0;
    for (const [r, v] of this.regs) {
      const x = parseInt(v, 16);
      if (r === '38') lo = x;
      else if (r === '39') hi = x;
      else if (r === '30' && v === 'C1FE' && !f) f = hi * 65536 + lo;
    }
    return f / 1e5;
  }
  end() { this.p.stdin.write('QUIT\n'); this.p.kill(); }
}

const r = new Emu();
await r.cmd('ping');
await r.type('145500');
await r.key('AB');
await r.type('446000');
await r.key('AB');                       // A: 145.5, B: 446.0, A selected
await r.set('WATCH MODE', 'SINGLE WATCH');
const near = (a, b) => Math.abs(a - b) < 0.01;
let a = await r.ptt('a'), b = await r.ptt('b');
check(near(a, 145.5) && near(b, 446), `both sides shown, each PTT its own: ${a} ${b}`);
await r.set('WATCH MODE', 'SINGLE VFO');
a = await r.ptt('a'); b = await r.ptt('b');
check(near(a, 145.5) && near(b, 145.5), `SINGLE VFO on A: ${a} ${b}`);
await r.key('AB');
a = await r.ptt('a'); b = await r.ptt('b');
check(near(a, 446) && near(b, 446), `SINGLE VFO on B: ${a} ${b}`);
await r.key('AB');
await r.set('SHIFT', '-');
await r.set('OFFSET', 0.6).catch(() => {});
a = await r.ptt('a');
console.log('      with SHIFT -: ' + a);
check(a > 100 && a < 145.5, 'the VFO transmits below its receive frequency');

await r.set('BACKLIGHT', '5S');
await r.set('LAMP PRESS', 'TONE SCAN');
r.regs.length = 0;
await r.key('LAMP');
const scan = r.regs.filter(x => x[0] === '51' && x[1] === '0300').length;
check(scan > 0, 'TONE SCAN on the flashlight key starts the scan of the chip');
r.regs.length = 0;
await r.key('LAMP');
check(r.regs.some(x => x[0] === '51' && x[1] !== '0300'), 'and again: the VFO\'s own setting back');

// the radio's own keys (KEY n), not the link's: those act at once
const press = async n => { r.p.stdin.write(`KEY ${n}\n`); await r.wait(900); };
const MENU = 5, EQ = 0;
await r.set('= PRESS', 'WATCH MODE');
const row = async n => { for (const s of (await readConf(r)).sections) for (const x of await readSection(r, s.id)) if (x.name === n) return x.value; };
const watch = await row('WATCH MODE');
await r.wait(9000);                      // dark
await press(MENU);
check((await r.state()).includes('screen MAIN'), 'the first key in the dark only lights the screen');
await press(MENU);
check((await r.state()).includes('screen MENU'), 'and the next one works');
await r.key('EXIT');
await r.wait(9000);
await press(EQ);
check(await row('WATCH MODE') === watch, 'so does =');
await press(EQ);
check(await row('WATCH MODE') !== watch, 'and works the second time');
await r.wait(9000);
await r.key('MENU');
check((await r.state()).includes('screen MENU'), 'a key from the PC or the remote works in the dark');
await r.key('EXIT');
await r.wait(9000);
a = await r.ptt('a');
check(a > 100, 'PTT in the dark transmits at once: ' + a);
r.end();
console.log(bad ? bad + ' FAILED' : 'requests_emu: all passed');
process.exit(bad ? 1 : 0);
