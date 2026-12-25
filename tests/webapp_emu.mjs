// The radio's side of apps' web pages (docs/WEB-APPS.md) against the built image in the emulator: !open starts the
// apps repo's WEB DEMO, !state names it, !app reaches it and MENU on it sends a "#msg" line.
//   node tests/webapp_emu.mjs
import { spawn } from 'node:child_process';
import { createInterface } from 'node:readline';
import { LineLink } from '../web/lib/remote.js';
import { openApp } from '../web/lib/webapp.js';
import { buildExtra, extImage } from './userbuild.mjs';
import { PYTHON, ISA } from './python.mjs';

const p = spawn(PYTHON, ['emu/boot_chain.py', '--isa', ISA, '--serve', '--ext',
  extImage([await buildExtra('webdemo')], 'build/tmp/web_ext.bin')], { stdio: ['pipe', 'pipe', 'inherit'] });
let bad = 0;
const check = (ok, what) => { bad += !ok; console.log((ok ? 'ok    ' : 'FAIL  ') + what); };
const events = [];

class Emu extends LineLink {
  constructor() {
    super();
    this.onEvent = e => events.push(e);
    createInterface({ input: p.stdout }).on('line', l => { if (l !== '.') this.gotText(l + '\n'); });
  }
  async write(b) { p.stdin.write(new TextDecoder().decode(b).replace(/\r\n/, '\n') + '\n\n'); }
}
const link = new Emu();
const cmd = c => link.cmd(c, 300000);
const fails = c => cmd(c).then(() => false, e => e.message.startsWith('err'));

check(openApp(await cmd('state')) === '', 'nothing open at the start');
check(await fails('open NO SUCH APP'), '!open of an app that is not there: @err');
await cmd('open WEB DEMO');
check(openApp(await cmd('state')) === 'WEB_DEMO', '!open WEB DEMO: it is open');
check((await cmd('app Hello radio')).includes('shown'), '!app reaches it and it answers');
await cmd('key MENU');
for (let i = 0; i < 8 && !events.some(e => e.startsWith('msg ')); i++) await cmd('state');
check(events.includes('msg Hello from the radio'), 'MENU on the radio: ' + (events.find(e => e.startsWith('msg ')) || 'no line'));
await cmd('open WEB DEMO');
check(openApp(await cmd('state')) === 'WEB_DEMO', '!open again: still open');
p.kill();
process.exit(bad ? 1 : 0);
