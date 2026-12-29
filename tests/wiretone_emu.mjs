// WIRE TEST (tests/wiretone_app.c) built as the page does and run in the built image in the emulator, which has no wire and no tone.
//   node tests/wiretone_emu.mjs            (needs build/fw and build/site)
import { spawn } from 'node:child_process';
import { createInterface } from 'node:readline';
import { readFileSync } from 'node:fs';
import { LineLink } from '../web/lib/remote.js';
import { readConf, readSection, readOptions, putSetting } from '../web/lib/settings.js';
import { buildCode, extImage } from './userbuild.mjs';
import { PYTHON, ISA } from './python.mjs';

const mod = await buildCode(readFileSync('tests/wiretone_app.c', 'utf8').replace(/\r/g, ''));
console.log('built:', mod.data.length, 'bytes');
const ext = extImage([mod], 'build/tmp/wiretone_ext.bin');
let bad = 0;
const check = (ok, what) => { bad += !ok; console.log((ok ? 'ok    ' : 'FAIL  ') + what); };
const p = spawn(PYTHON, ['emu/boot_chain.py', '--isa', ISA, '--serve', '--lcd', '--ext', ext], { stdio: ['pipe', 'pipe', 'inherit'] });
class Emu extends LineLink {
  constructor() {
    super();
    createInterface({ input: p.stdout }).on('line', l => { if (l !== '.' && l[0] !== '#') this.gotText(l + '\n'); });
  }
  async write(b) { p.stdin.write(new TextDecoder().decode(b).replace(/\r\n/, '\n') + '\n\n'); }
}
const link = new Emu();
const cmd0 = link.cmd.bind(link);
link.cmd = c => cmd0(c, 300000);
const state = async () => (await link.cmd('state'))[0];
const up = async () => Number(/up_ms (\d+)/.exec(await state())[1]);
const idle = async n => { for (let i = 0; i < n; i++) await link.cmd('ping'); };
const wait = async ms => { const t = await up(); while (await up() - t < ms) await idle(40); };
const key = async (k, ms = 70) => { await link.cmd(`key ${k} ${ms}`); await idle(50); };
const home = async () => { for (let i = 0; i < 4 && !(await state()).includes('screen MAIN'); i++) await key('EXIT'); };
const open = async name => {                 // by the flashlight key (BUTTON MAP), as the apps' places in the menu vary
  const conf = await readConf(link);
  for (const sec of conf.sections) {
    const r = (await readSection(link, sec.id)).find(x => x.name === 'LAMP PRESS');
    if (r) { await putSetting(link, r.id, (await readOptions(link, r)).indexOf(name)); break; }
  }
  await home();
  await key('LAMP');
  const s = await state();
  check(s.includes('app ' + name.replace(/ /g, '_')), 'open ' + name + ': ' + s);
};

await link.cmd('ping');
await open('WIRE TEST');
await wait(1500);
console.log((await link.cmd('screen')).join('\n'));
await wait(6000);
const s = (await link.cmd('screen')).join('\n');
console.log(s);
check(/NO SAMPLES/.test(s) && /6000 +-/.test(s), 'it goes through every tone (the emulator does not run the sampler)');
await home();
check(/screen MAIN .* RX /.test(await state()), 'left, receiving: ' + await state());
p.kill();
process.exit(bad ? 1 : 0);
