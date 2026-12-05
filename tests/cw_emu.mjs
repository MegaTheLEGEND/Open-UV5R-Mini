// MORSE's CW RADIO screen in the built image in the emulator: the image's APP_RF marker, opened from BUTTON MAP, 5 into
// CW RADIO, the first frame, EXIT back to MORSE, EXIT to MAIN with the radio receiving.
// The keying itself is tests/cw_app_host.py's and tests/radio_host.py's: in this emulator the serve link is the cable,
// and app/serialguard.c refuses a CW grant for 500 ms after any remote command (its point: the cable is not the app's),
// so the harness cannot put the screen in CW TX and hold a contact without tripping the guard it is testing. The one
// thing a radio adds is the mark on the air; docs/APP-API-PLAN.md's port table says so.
//   node tests/cw_emu.mjs
// Needs build/site (the page's toolchain) and the apps checkout (UV5R_APPS or ../UV-5R-Mini-Apps); says so and exits 0
// without either.
import { spawn } from 'node:child_process';
import { existsSync } from 'node:fs';
import { createInterface } from 'node:readline';
import { LineLink } from '../web/lib/remote.js';
import { readConf, readSection, readOptions, putSetting } from '../web/lib/settings.js';

const APPS = process.env.UV5R_APPS || '../UV-5R-Mini-Apps';
if (!existsSync('build/site') || !existsSync(`${APPS}/morseapp/cw.c`)) {
  console.log('skip: needs build/site and the apps checkout (UV5R_APPS)');
  process.exit(0);
}
const { buildExtra, extImage } = await import('./userbuild.mjs');

let bad = 0;
const check = (ok, what) => { bad += !ok; console.log((ok ? 'ok    ' : 'FAIL  ') + what); };

class Emu extends LineLink {
  constructor(ext) {
    super();
    this.texts = [];
    this.p = spawn(process.env.PYTHON || 'python',
      ['emu/boot_chain.py', '--isa', process.env.PI32V2_ISA || '../pi32v2-isa', '--serve', '--texts', ...(ext ? ['--ext', ext] : [])],
      { stdio: ['pipe', 'pipe', 'inherit'] });
    createInterface({ input: this.p.stdout }).on('line', l => {
      if (l.startsWith('#text ')) this.texts.push(l.slice(6).split(' ').slice(2).join(' '));
      else if (l[0] !== '#' && l !== '.') this.gotText(l + '\n');
    });
  }
  async write(b) { this.p.stdin.write(new TextDecoder().decode(b).replace(/\r\n/, '\n') + '\n\n'); }
  cmd(c) { return super.cmd(c, 300000); }
  async state() { return (await this.cmd('state'))[0]; }
  async up() { return Number(/up_ms (\d+)/.exec(await this.state())[1]); }
  async idle(n) { for (let i = 0; i < n; i++) await this.cmd('ping'); }
  async wait(ms) { const t = await this.up(); while (await this.up() - t < ms) await this.idle(30); }
  async key(k, ms = 70) { await this.cmd(`key ${k} ${ms}`); await this.wait(ms + 200); }
  async home() { for (let i = 0; i < 5 && !(await this.state()).includes('screen MAIN'); i++) await this.key('EXIT'); }
  async rows() {
    const s = (await readConf(this)).sections.find(x => x.name === 'BUTTON MAP');
    return s ? readSection(this, s.id) : [];
  }
  async set(n, what) {
    const r = (await this.rows()).find(x => x.name === n), o = await readOptions(this, r);
    const got = await putSetting(this, r.id, o.indexOf(what));
    return got.value === what;
  }
  end() { this.p.stdin.write('QUIT\n'); this.p.kill(); }
}

const m = await buildExtra('morseapp');
if (!(m.data[44] === 0x52 && m.data[45] === 0x46 && m.data[46] === 0)) {
  console.log(`FAIL: the header's modes area is ${JSON.stringify([...m.data.subarray(44, 48)])}, not "RF": MODULES_RfAllowed would refuse every grant`);
  process.exit(1);
}
console.log('ok: the app declares APP_RF, the page wrote "RF" into its header');
const data = Buffer.from(m.data);
data[32] = 30;
const r = new Emu(extImage([{ data, name: m.name, id: 30, ver: m.ver }]));
const reg = async n => Number.parseInt((await r.cmd(`bk ${n.toString(16)}`))[0].replace(/^.*=/, ''), 16);
try {
  await r.cmd('ping');
  await r.home();
  check(await r.set('= PRESS', m.name), 'MORSE in BUTTON MAP');
  r.texts.length = 0;
  await r.key('EQ');
  check((await r.state()).includes('app MORSE'), 'MORSE opens');
  r.texts.length = 0;
  await r.key('5');
  await r.wait(400);
  check(r.texts.some(t => t.includes('CW RADIO')), 'CW RADIO draws its title');
  check(r.texts.some(t => t.includes('PTT-A DIT')), 'CW RADIO shows the paddles');
  check(r.texts.some(t => /WPM/.test(t)), 'CW RADIO shows the speed');
  check(r.texts.some(t => t.includes('LOCAL READY')), 'the screen starts in LOCAL practice, no grant asked for');
  check((await r.state()).includes('app MORSE'), 'the CW screen is MORSE, not another app');
  await r.key('EXIT');
  await r.wait(300);
  check((await r.state()).includes('app MORSE'), 'EXIT from CW RADIO goes back to MORSE');
  await r.key('EXIT');
  check((await r.state()).includes('screen MAIN'), 'EXIT leaves MORSE');
  const tx = await reg(0x52);
  check((tx & 0x8000) === 0, `after EXIT the radio is receiving (REG_52 ${tx.toString(16)})`);
} finally {
  r.end();
}
console.log(bad ? `FAIL: ${bad}` : 'cw_emu: all passed');
process.exit(bad ? 1 : 0);
