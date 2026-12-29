// SSTV in UV5R_APPS. Pass --decoders with the RX AUDIO companion apps. Build the system
// with ENABLE_DEBUGGING=1. The emulator has registers, no analog circuit.
// node tests/sstv_rx_emu.mjs [--dir build/fw] [--lcd]
import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { createInterface } from 'node:readline';
import { mkdirSync } from 'node:fs';
import { buildExtra, extImage } from './userbuild.mjs';
import { PYTHON, ISA } from './python.mjs';
import { LineLink } from '../web/lib/remote.js';
import { readConf, readSection, readOptions, putSetting } from '../web/lib/settings.js';
import { lcdPng } from './lcd_png.mjs';

const dir = process.argv.includes('--dir') ? process.argv[process.argv.indexOf('--dir') + 1] : 'build/fw';
const lcd = process.argv.includes('--lcd');
const app = await buildExtra('sstv');
const decoders = [];
if (process.argv.includes('--decoders')) {
  for (const dir of ['audiolink', 'dmr', 'nxdn', 'p25', 'p25p2', 'dpmr', 'dstar', 'm17', 'ysf', 'pager-decoder'])
    decoders.push(await buildExtra(dir));
}
mkdirSync('build/tmp', { recursive: true });
const ext = extImage([app, ...decoders], 'build/tmp/rx-sstv-' + process.pid + '.bin', null, true);
const p = spawn(PYTHON, ['emu/boot_chain.py', '--isa', ISA, '--dir', dir, '--serve', '--calib', '--ext', ext,
  ...(lcd || decoders.length ? ['--lcd'] : [])], { stdio: ['pipe', 'pipe', 'inherit'] });
const link = new LineLink();
let pic;
createInterface({ input: p.stdout }).on('line', l => {
  assert(!l.includes('EXT WRITE OUTSIDE'), l);
  if (l.startsWith('#lcd ') && !l.endsWith(' same')) pic = l.split(' ')[2];
  if (l !== '.' && l[0] !== '#') link.gotText(l + '\n');
});
link.write = async b => p.stdin.write(new TextDecoder().decode(b).replace(/\r\n/g, '\n') + '\n\n');
const cmd = c => link.cmd(c, 120000).catch(e => { throw new Error(c + ': ' + e.message); });
const read = async a => parseInt((await cmd('r ' + a))[0].split(':')[1], 16);
const wait = async (turns = 80) => { for (let i = 0; i < turns; i++) await cmd('ping'); };
const key = async k => { await cmd('key ' + k + ' 70'); await wait(); };
const snap = async name => {
  if (!lcd) return;
  p.stdin.write('LCD\n');
  await cmd('ping');
  mkdirSync('build/ui', { recursive: true });
  lcdPng('build/ui/' + name + '.png', pic);
};
try {
  const sys = (await readConf({ cmd })).sections.find(s => s.name === 'SYSTEM');
  const rx = (await readSection({ cmd }, sys.id)).find(s => s.name === 'RX AUDIO');
  const mask = (1 << 21) | (1 << 25);
  const drive = (await read('1e19c4')) & mask;
  assert(drive);
  async function check(channel) {
    assert.equal((await read('1e19c4')) & mask, channel === 15 ? 0 : drive);
    assert.equal((await read('1e19ec') >>> 24) & 127, channel === 15 ? 0x71 : 0x73);
    assert.equal((await read('1e0500')) & 1, channel ? 1 : 0);
    if (channel) assert.equal((await read('1e3100') >> 8) & 15, channel);
  }
  assert.equal(rx.value, 'AUTO');
  // Open SSTV on a fresh radio before writing any setting.
  for (const channel of [11, 15]) {
    if (channel === 15) assert.equal((await putSetting({ cmd }, rx.id, 1)).value, 'INTERNAL');
    await wait();
    if (lcd && channel === 15) {
      await key('MENU');
      const last = /SYSTEM\s+\d+-(\d+)/.exec((await cmd('screen')).join('|'))[1];
      for (const d of last) await key(d);
      assert.match((await cmd('screen')).join('|'), /RX AUDIO/);
      await snap('rx_audio');
      await key('EXIT');
      await key('EXIT');
    }
    await cmd('open SSTV');
    await wait();
    assert.match((await cmd('state'))[0], /app SSTV /);
    const picture = (await cmd('screen')).join('|');
    assert.doesNotMatch(picture, /BUSY|NO MEMORY|NO IO/);
    if (decoders.length) {
      assert.match(picture, channel === 15 ? /INTERNAL/ : /WIRE/);
      assert.match(picture, /WAIT/);
    }
    await check(channel);
    if (channel === 15) await snap('rx_sstv');
    await key('EXIT');
    assert.match((await cmd('state'))[0], /screen MAIN/);
    await check(0);
    console.log('SSTV', app.size, 'bytes, ADC', channel, 'and release OK');
  }
  const ch = (await readConf({ cmd })).sections.find(s => s.name === 'CHANNEL');
  if (decoders.length) {
    // SSTV starts its own Bluetooth link. Test the decoders separately with
    // Bluetooth off. boot_chain has blank clock registers, so model the boot
    // PLL and idle flash cache to exercise the real clock_fast/clock_back.
    const bt = (await readConf({ cmd })).sections.find(s => s.name === 'BLUETOOTH');
    assert.equal((await readSection({ cmd }, bt.id)).find(s => s.name === 'BLUETOOTH').value, 'OFF');
    await cmd('w 1e000c 1c2');  // CLK_CON0, CPU on PLL
    await cmd('w 1e0014 ce0');  // CLK_CON2, 192 / 4
    await cmd('w 101000 20');   // DSP_CON, cache idle
    async function checkDecoder(channel) {
      await check(channel);
      // A sampling decoder holds 160 MHz (480 / 3). POCSAG, EXIT and FM use 48.
      assert.equal((await read('1e0014')) & 0x3f, channel ? 7 : 0x20, 'CPU clock selection');
      assert.equal((await read('1e0008')) & 0x77ff, channel ? 0x300 : 0, 'clock dividers');
    }
    const mod = (await readSection({ cmd }, ch.id)).find(s => s.name === 'MODULATION');
    const options = await readOptions({ cmd }, mod);
    const state = async () => (await cmd('state'))[0];
    const press = async k => { await cmd('key ' + k + ' 70'); await wait(32); };
    for (const source of [0, 1]) {
      const channel = source ? 15 : 11;
      await putSetting({ cmd }, rx.id, source ? 1 : 2);
      for (const { name } of decoders) {
        await cmd('open ' + name);
        await wait(32);
        assert((await state()).includes('app ' + name.replaceAll(' ', '_')), name);
        const screen = (await cmd('screen')).join('|');
        if (name === 'AUDIO LINK') {
          assert(screen.includes(source ? 'NEEDS WIRE' : 'VOICE ONLY'), screen);
          assert(screen.includes(source ? 'INTERNAL' : 'WIRE'), screen);
          if (lcd) await snap('rx_link_' + source);
        } else {
          if (name === 'PAGER') await press('3'); // FLEX
          else assert(source ? screen.includes('NO VOICE') : /WIRE RX|NO WIRE[?]/.test(screen), screen);
          await press('MENU');
          await checkDecoder(channel);
          if (lcd) await snap('rx_' + name + '_' + source);
          if (name === 'PAGER') {
            assert((await cmd('screen')).join('|').includes(source ? 'FLX INT' : 'FLX WIRE'));
            await press('9'); // the chip modem alone
            await checkDecoder(0);
            assert.match((await cmd('screen')).join('|'), /POC CHIP/);
            await press('9');
            await checkDecoder(channel);
            assert((await cmd('screen')).join('|').includes(source ? 'P+F INT' : 'P+F WIRE'));
          }
          await press('EXIT');
        }
        if (!(await state()).includes('screen MAIN')) await press('EXIT');
        assert.match(await state(), /screen MAIN/);
        await checkDecoder(0);
        console.log(name, 'source', source, 'and release OK');
      }
      for (const name of ['DMR', 'NXDN48', 'NXDN96', 'P25', 'DPMR', 'D-STAR', 'M17', 'YSF', 'FLEX', 'POCSAG']) {
        assert(options.includes(name) && options.includes('FM'), name);
        await putSetting({ cmd }, mod.id, options.indexOf(name));
        for (let i = 0; i < 8 && !(await state()).includes('mode ' + name); i++) await wait(40);
        assert((await state()).includes('mode ' + name), name);
        await wait(26);
        await checkDecoder(channel);
        await putSetting({ cmd }, mod.id, options.indexOf('FM'));
        await wait(50);
        await checkDecoder(0);
        console.log('mode', name, 'source', source, 'and release OK');
      }
    }
  }
  const sql = (await readSection({ cmd }, ch.id)).find(s => s.name === 'SQUELCH');
  await putSetting({ cmd }, sql.id, 0);
  await putSetting({ cmd }, rx.id, 1);
  await cmd('audio 1');
  await wait();
  await check(15);
  await putSetting({ cmd }, rx.id, 2);
  await wait();
  await check(11);
  await cmd('audio 0');
  await wait();
  await check(0);
  console.log('Listen changes source and stops OK');
} finally {
  p.kill();
}
