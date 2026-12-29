// AUDIO LINK has RAM of its own, taken from Bluetooth, which stops for it: not opened while a phone is on the link; opened and left without
// headphones, Bluetooth is on again. The built image in the emulator, the controller stubbed (emu/boot_chain.py --bt).
//   node tests/reslink_emu.mjs [--dir build/fw]   (needs build/site, and the apps repo: UV5R_APPS)
import { spawn } from 'node:child_process';
import { createInterface } from 'node:readline';
import { LineLink } from '../web/lib/remote.js';
import { readConf, readSection, readOptions, putSetting } from '../web/lib/settings.js';
import { buildExtra, extImage } from './userbuild.mjs';
import { PYTHON, ISA } from './python.mjs';

let bad = 0;
const check = (ok, what) => { bad += !ok; console.log((ok ? 'ok    ' : 'FAIL  ') + what); };
const at = process.argv.indexOf('--dir'), dir = at > 0 ? ['--dir', process.argv[at + 1]] : [];
class Emu extends LineLink {
  constructor(ext) {
    super();
    this.bt = []; this.reserved = 0;
    this.p = spawn(PYTHON, ['emu/boot_chain.py', '--isa', ISA, '--serve', '--bt', '--calib', '--ext', ext, ...dir], { stdio: ['pipe', 'pipe', 'inherit'] });
    createInterface({ input: this.p.stdout }).on('line', l => {
      if (l.startsWith('#bt ')) this.bt.push(+l.slice(4));
      else if (l === '#reserve') this.reserved++;
      else if (l !== '.' && l[0] !== '#') this.gotText(l + '\n');
    });
  }
  async write(b) { this.p.stdin.write(new TextDecoder().decode(b).replace(/\r\n/, '\n') + '\n\n'); }
  cmd(c) { return super.cmd(c, 300000); }
  async state() { return (await this.cmd('state'))[0]; }
  async wait(ms) { const up = async () => Number(/up_ms (\d+)/.exec(await this.state())[1]), t = await up(); while (await up() - t < ms) for (let i = 0; i < 20; i++) await this.cmd('ping'); }
}
const r = new Emu(extImage([await buildExtra('audiolink')]));
await r.cmd('ping');
for (const s of (await readConf(r)).sections)
  for (const x of await readSection(r, s.id))
    if (x.name === 'BLUETOOTH') await putSetting(r, x.id, (await readOptions(r, x)).indexOf('ON'));
await r.wait(800);
check(r.bt.at(-1) === 1, 'BLUETOOTH is on: ' + r.bt);
const before = r.bt.length;
r.p.stdin.write('PHONE 1\n');
await r.cmd('open AUDIO LINK').catch(() => {});
await r.wait(400);
check((await r.state()).includes('screen MAIN') && !r.reserved && r.bt.length === before, 'a phone is connected: not opened, Bluetooth untouched');
r.p.stdin.write('PHONE 0\n');
await r.cmd('open AUDIO LINK');
await r.wait(400);
check((await r.state()).includes('app') && r.reserved === 1, 'no phone: it opens');
await r.cmd('key EXIT 70');
await r.wait(1200);
check((await r.state()).includes('screen MAIN') && r.bt.at(-1) === 1, 'left without headphones: Bluetooth is on again: ' + r.bt);
r.p.stdin.write('QUIT\n'); r.p.kill();
console.log(bad ? 'reslink_emu: FAILED' : 'reslink_emu: all passed');
process.exit(bad ? 1 : 0);
