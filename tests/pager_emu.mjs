// PAGER (UV-5R-Mini-Apps) in the built image in the emulator: a POCSAG page handed over by the emulated chip's FSK modem, in the app and as the
// main screen's mode. The emulated modem gives its bytes as fast as they are read: the timing is tests/pager_host.py's.
//   node tests/pager_emu.mjs [--dir build/fw]   (needs build/site and UV-5R-Mini-Apps)
import { spawn } from 'node:child_process';
import { createInterface } from 'node:readline';
import { mkdirSync } from 'node:fs';
import { LineLink } from '../web/lib/remote.js';
import { readConf, readSection, readOptions, putSetting } from '../web/lib/settings.js';
import { modesOf } from '../web/lib/userapp.js';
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
  hear(hex) { this.p.stdin.write(`FSK ${hex}\n`); }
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

if (!appNames().includes('pager-decoder')) { console.log('pager_emu: skipped (no apps checkout)'); process.exit(0); }

// a transmission from inside its preamble on: 20 bytes of it, then the batches
const bch = d => {
  let r = d << 10;
  for (let i = 30; i > 9; i--) if (r >>> i & 1) r ^= 0x769 << (i - 10);
  let w = (d << 10 | r) << 1, p = 0;
  for (let i = 0; i < 32; i++) p ^= w >>> i & 1;
  return (w | p) >>> 0;
};
const page = (cap, func, text) => {
  const words = Array((cap & 7) * 2).fill(0x7A89C197);
  words.push(bch((cap >>> 3) << 2 | func));
  const bits = [...text + '\x04'].flatMap(c => [0, 1, 2, 3, 4, 5, 6].map(k => c.charCodeAt(0) >> k & 1));
  while (bits.length % 20) bits.push(0);
  for (let i = 0; i < bits.length; i += 20) words.push(bch(1 << 20 | parseInt(bits.slice(i, i + 20).join(''), 2)));
  do words.push(0x7A89C197); while (words.length % 16);
  let hex = 'aa'.repeat(20);
  words.forEach((w, i) => { hex += (i % 16 ? '' : '7cd215d8') + w.toString(16).padStart(8, '0'); });
  return hex + 'aa'.repeat(8);
};

const app = await buildExtra('pager-decoder');
check(String(modesOf(appCode('pager-decoder'))) === 'POCSAG,FLEX', 'PAGER says its two modes');
mkdirSync('build/tmp', { recursive: true });
const r = new Emu(extImage([app], `build/tmp/pager_ext_${process.pid}.bin`, null, true));
for (const k of '446006') await r.key(k);
await r.wait(1700);
const lamp = await r.row('LAMP PRESS');
await putSetting(r, lamp.id, (await readOptions(r, lamp)).indexOf('PAGER'));
await r.key('LAMP'); await r.wait(600);
check(/app PAGER/.test(await r.state()), 'PAGER opens');
await r.key('9'); await r.key('MENU'); await r.wait(500);      // 9: the chip's modem; receive audio is tests/pager_audio_host.py
const count = async () => (await r.cmd('app s')).join(' ');
const bk = async a => /([0-9A-F]{4})\s*$/i.exec((await r.cmd('bk ' + a))[0])?.[1].toUpperCase();
check(await bk('58') === '03F1' && await bk('72') === '3065' && await bk('5A') === 'AAAA' && await bk('5D') === 'FFE0', 'the modem is on: 1200 bits/s, waiting for a preamble');
r.hear(page(1234567, 3, 'TEST PAGE FROM THE EMULATOR'));
await r.wait(3000);
let s = await count();
check(/ syn 1 good \d+ bad 0 slips 0 e01 0 e10 0 pages 1$/.test(s), 'a page is read in the app: ' + s);
r.hear(page(77, 3, 'A SECOND ONE'));
await r.wait(3000);
s = await count();
check(/ syn 2 .* pages 2$/.test(s), 'and another one: ' + s);
await r.key('EXIT'); await r.key('EXIT'); await r.wait(800);
check(/screen MAIN/.test(await r.state()) && await bk('58') === '0000', 'EXIT leaves, the modem off');
const row = await r.row('MODULATION'), list = await readOptions(r, row);
await putSetting(r, row.id, list.indexOf('POCSAG'));
await r.wait(3500);
const steps = async () => Number(/up_ms (\d+)/.exec(await r.state())[1]);
check(/mode POCSAG/.test(await r.state()) && await bk('58') === '0000', 'POCSAG runs as the main screen\'s mode, by receive audio: the chip\'s modem is off');
const before = await steps(); await r.wait(3000);
check(/mode POCSAG/.test(await r.state()) && await steps() > before, 'and it runs on');
await putSetting(r, row.id, list.indexOf('FM'));
await r.wait(1500);
check(!/mode POCSAG/.test(await r.state()) && await bk('58') === '0000', 'FM: it stops, the modem off');
r.end();
console.log(bad ? bad + ' FAILED' : 'pager_emu: all passed');
process.exit(bad ? 1 : 0);
