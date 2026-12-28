// FM RADIO's presets in the built image in the emulator: saved, played, deleted, kept over leaving the app, and drawn. The
// emulator has no FM receiver, so there is no sound, level or RDS here (tests/fmradio_host.py has them made up).
//   node tests/fmradio_emu.mjs [--dir build/fw] [--tx]     --tx: the image was built with ENABLE_APP_FMTX=1, and 0 transmits
import { spawn } from 'node:child_process';
import { createInterface } from 'node:readline';
import { LineLink } from '../web/lib/remote.js';
import { readConf, readSection, readOptions, putSetting } from '../web/lib/settings.js';
import { PYTHON, ISA } from './python.mjs';

const di = process.argv.indexOf('--dir'), TX = process.argv.includes('--tx');
const p = spawn(PYTHON, ['emu/boot_chain.py', '--isa', ISA, '--dir', di > 0 ? process.argv[di + 1] : 'build/fw', '--serve', '--lcd'], { stdio: ['pipe', 'pipe', 'inherit'] });
let bad = 0, lcd = '';
const check = (ok, what) => { bad += !ok; console.log((ok ? 'ok    ' : 'FAIL  ') + what); };
class Emu extends LineLink {
  constructor() {
    super();
    createInterface({ input: p.stdout }).on('line', l => {
      if (l.startsWith('#lcd ')) { const x = l.split(' ')[2]; if (x !== 'same') lcd = x; }
      else if (l !== '.' && !l.startsWith('#bar ')) this.gotText(l + '\n');
    });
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

const shown = async () => (await link.cmd('screen')).join('\n');
const type = async t => { for (const c of t) await key(c); };

await link.cmd('ping');
await open('FM RADIO');
await wait(1500);
await type('1011');
let s = await shown();
check(/MENU PRESETS/.test(s) && /MHZ/.test(s), 'the main FM screen');
p.stdin.write('LCD\n');
await idle(3);
const gap = lcd.slice(114 * 128 * 4, 118 * 128 * 4).match(/.{4}/g) || [];
check(gap.length === 512 && new Set(gap).size === 1, 'nothing left between the presets and the hint line');
if (TX) {                                    // no FM block here either: it goes on air, or says that it did not start; it must not type a 0
  check(/1 *0 *1 *\. *1/.test(s), 'the frequency in the font');
  await key('0');
  s = await shown();
  console.log(s);
  check(/ON AIR/.test(s) || /DID NOT START/.test(s), '0 switches to transmit');
  if (/ON AIR/.test(s)) await key('0');
  await wait(3000);
  s = await shown();
  check(/MENU PRESETS/.test(s) && !/ON AIR/.test(s), 'and listens again');
}
await key('MENU');
s = await shown();
check(/PRESETS/.test(s) && /SAVES HERE/.test(s), 'MENU: the presets, an empty one');
await key('EQ');
check(/SAVED AS 1/.test(await shown()), '= saves it');
check(/101\.1/.test(await shown()), 'and shows it');
await key('EXIT');
await type('885');
await key('MENU');
await key('MENU');
await key('EXIT');
await home();
check(!(await state()).includes('app '), 'left');
await open('FM RADIO');
await wait(1500);
await key('MENU');
s = await shown();
check(/101\.1/.test(s) && /88\.5/.test(s), 'both kept');
await key('1');
check(/MENU PRESETS/.test(await shown()), '1 plays the first');
await key('MENU');
await key('0');
check(/0 AGAIN/.test(await shown()), '0 asks');
await key('0');
s = await shown();
check(!/101\.1 /.test(s.replace(/PRESETS.*/, '')) && /88\.5/.test(s), '0 again deletes only that one');
await key('EXIT');
await home();
check((await state()).includes('screen MAIN'), 'main screen');
p.kill();
console.log('fmradio_emu: ' + (bad ? bad + ' FAILED' : 'all passed'));
process.exit(bad ? 1 : 0);
