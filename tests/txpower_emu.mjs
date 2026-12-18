// Test the POWER shortcut with a synthetic TX POWER+ shelf record.
// Run node tests/txpower_emu.mjs with a built image and build/site.
import { spawn } from 'node:child_process';
import { createInterface } from 'node:readline';
import { readFileSync, writeFileSync } from 'node:fs';
import { LineLink } from '../web/lib/remote.js';
import { readConf, readSection, readOptions, putSetting } from '../web/lib/settings.js';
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

// Only the two original HIGH rows exist. Use synthetic values within
// the emulator's calibration. The default receive frequency is 145.520.
const source = readFileSync('tools/txplus.c', 'utf8');
const app = await buildCode(source);
const renamed = await buildCode(source.replace('USER_APP("TX POWER+"', 'USER_APP("ALT POWER"'));
const record = Buffer.alloc(250);
for (let i = 0; i < 2; i++) {
  record.writeUInt32LE(i ? 43500000 : 14500000, i * 10);
  record.set(i ? [11, 21, 31] : [10, 20, 30], i * 10 + 4);
}

async function test(mods, expected) {
  extImage(mods, FILE, null, true);
  const flash = readFileSync(FILE);
  // Two LOW memory channels on the same band. Only 023 has an offset.
  for (const [index, rx, tx] of [[22, 0x43902500, 0x43142500], [23, 0x43350000, 0x43350000]]) {
    const channel = flash.subarray(index * 32, index * 32 + 32);
    channel.fill(0);
    channel.writeUInt32LE(rx, 0);
    channel.writeUInt32LE(tx, 4);
    channel[14] = 1;
  }
  let addr = 0x101000;
  for (const mod of mods) {
    addr += sectorsOf(mod.data.length) * 4096;
    [0x31414441, 1, 0x47503131, crc32(record), 250].forEach((v, i) => flash.writeUInt32LE(v, addr + i * 4));
    record.copy(flash, addr + 20);
    addr += 8192;
  }
  writeFileSync(FILE, flash);

  let r = new Emu();
  try {
    await r.cmd('ping');
    if (mods.length === 1) {
      const section = (await readConf(r)).sections.find(s => s.name === 'BUTTON MAP');
      const buttons = await readSection(r, section.id);
      for (const name of ['LAMP PRESS', 'A/B HOLD']) {
        const button = buttons.find(s => s.name === name);
        const options = await readOptions(r, button);
        const mapped = await putSetting(r, button.id, options.indexOf('POWER'));
        check(mapped.value === 'POWER', name + ' mapped to POWER');
      }
    }
    if (mods.length === 1) {
      const section = (await readConf(r)).sections.find(s => s.name === 'CHANNEL');
      const rows = await readSection(r, section.id);
      const put = async (name, value) => (await putSetting(r, rows.find(s => s.name === name).id, value)).value;
      check(await put('TX POWER', 1) === 'LOW', 'channel starts on LOW');
      check(await put('FREQUENCY', '439.025') === '439.025 MHZ', 'repeater RX');
      check(await put('OFFSET', '7.6') === '7.6 MHZ' && await put('SHIFT', 2) === '-', 'TX is 431.425');
    }
    for (const [action, level] of expected) {
      if (action === 'hold 6') await r.key('6', 1000);
      if (action === 'F+6') { await r.key('#'); await r.key('6'); }
      if (action === 'LAMP') await r.key('LAMP');
      if (action === 'hold A/B') await r.key('AB', 1000);
      const screen = (await r.cmd('screen')).join('|');
      const ok = level === '!' ? screen.includes('MULTIPLE PROFILES')
                               : screen.includes('W ' + level + ' ') && screen.includes('POWER ' + level);
      check(ok, mods.map(m => m.name).join(' + ') + ' ' + action + ': ' + level);
      if (!ok) console.log(screen);
    }
    if (mods.length === 1) {
      const rows = await readSection(r, 0);
      check(rows.find(s => s.name === 'TX POWER').value === 'LOW', 'saved channel power stays LOW');
      check((await r.state()).includes('freq 439.025'), 'display stays on the RX frequency');
      const power = async () => (await readSection(r, 0)).find(s => s.name === 'TX POWER');
      await r.key('VM');
      const row = await power();
      check((await r.state()).includes(' MR 22 ') && row.value === 'LOW', 'channel 023, initially LOW');
      check((await readOptions(r, row)).join(',') === 'HIGH,LOW,OFF,L,M,H,P', 'channel TX POWER menu');
      check((await putSetting(r, row.id, 4)).value === 'M', '023 set to M from settings');
      await r.key('UP');
      check((await power()).value === 'LOW', '024 is independent');
      await r.key('6', 1000);
      check((await power()).value === 'L', '024 set to L with POWER');
      await r.key('DOWN');
      check((await power()).value === 'M', '023 still uses M');
      await r.wait(1500);
      r.p.stdin.write('EXT ' + FILE + '\n');
      await r.idle(5);
      const saved = readFileSync(FILE);
      check(saved.readUInt32LE(22 * 32 + 4) === 0x43142500 && saved[22 * 32 + 14] === 1,
            'repeater TX and stock LOW kept');
      r.p.kill();
      r = new Emu();
      await r.cmd('ping');
      check((await r.state()).includes(' MR 22 ') && (await power()).value === 'M', '023 after restart');
      check((await r.cmd('screen')).join('|').includes('W M '), '023 shows M after restart');
      await r.key('UP');
      check((await power()).value === 'L', '024 after restart');
      check((await r.cmd('screen')).join('|').includes('W L '), '024 shows L after restart');
      check((await putSetting(r, row.id, 1)).value === 'LOW', 'clear profile with normal channel power');
    }
  } finally {
    r.p.kill();
  }
}

await test([renamed], [['hold 6', 'L'], ['F+6', 'M'], ['LAMP', 'H'], ['hold A/B', 'P'], ['hold 6', 'L']]);
await test([app, renamed], [['hold 6', '!']]);
process.exit(bad ? 1 : 0);
