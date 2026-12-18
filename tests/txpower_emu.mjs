// Test the POWER shortcut with a synthetic TX POWER+ shelf record.
// Run node tests/txpower_emu.mjs with a built image and build/site.
import { spawn } from 'node:child_process';
import { createInterface } from 'node:readline';
import { readFileSync, writeFileSync } from 'node:fs';
import { LineLink } from '../web/lib/remote.js';
import { crc32 } from '../web/lib/patch.js';
import { sectorsOf } from '../web/lib/userapp.js';
import { buildCode, extImage } from './userbuild.mjs';
import { PYTHON, ISA } from './python.mjs';

let bad = 0;
const check = (ok, what) => { bad += !ok; console.log((ok ? 'ok    ' : 'FAIL  ') + what); };
const FILE = 'build/tmp/tx_ext.bin';


class Emu extends LineLink {
  constructor() {
    super();
    this.p = spawn(PYTHON, ['emu/boot_chain.py', '--isa', ISA, '--serve', '--lcd', '--calib', '--ext', FILE], { stdio: ['pipe', 'pipe', 'inherit'] });
    createInterface({ input: this.p.stdout }).on('line', l => {
      if (l.startsWith('EXT WRITE OUTSIDE')) check(false, l);
      else if (l !== '.' && l[0] !== '#') this.gotText(l + '\n');
    });
  }
  async write(b) { this.p.stdin.write(new TextDecoder().decode(b).replace(/\r\n/, '\n') + '\n\n'); }
  cmd(c) { return super.cmd(c, 300000); }
  async state() { return (await this.cmd('state'))[0]; }
  async up() { return Number(/up_ms (\d+)/.exec(await this.state())[1]); }
  async idle(n) { for (let i = 0; i < n; i++) await this.cmd('ping'); }
  async wait(ms) { const t = await this.up(); while (await this.up() - t < ms) await this.idle(30); }
  async key(k, ms = 70) { await this.cmd(`key ${k} ${ms}`); await this.wait(ms + 150); }
}

// The emulator supplies calibration with both gain fields at zero. Use
// three distinct bias codes below both the HIGH and LOW ceilings.
const app = await buildCode(readFileSync('tools/txplus.c', 'utf8'));
extImage([app], FILE, null, true);
const flash = readFileSync(FILE), addr = 0x101000 + sectorsOf(app.data.length) * 4096;
const record = Buffer.alloc(250);
for (let i = 0; i < 2; i++) {
  record.writeUInt32LE(14552000 + i * 0x80000000, i * 10);
  record.set([10, 20, 30], i * 10 + 4);
}
[0x31414441, 1, 0x47503131, crc32(record), 250].forEach((v, i) => flash.writeUInt32LE(v, addr + i * 4));
record.copy(flash, addr + 20);
writeFileSync(FILE, flash);

const r = new Emu();
try {
  await r.cmd('ping');
  for (const level of 'LMHPL') {
    await r.key('6', 1000);
    const screen = (await r.cmd('screen')).join('|');
    check(screen.includes('W ' + level + ' '), 'hold 6: ' + level);
  }
} finally {
  r.p.kill();
}
process.exit(bad ? 1 : 0);
