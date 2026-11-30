// Sleep in the built image in the emulator: the charger, then with an app open the receiver's duty cycle, a signal, asleep
// again, a key.
//   node tests/sleep_emu.mjs
import { spawn } from 'node:child_process';
import { createInterface } from 'node:readline';
import { readConf, readSection, putSetting } from '../web/lib/settings.js';
import { LineLink } from '../web/lib/remote.js';

const p = spawn('python', ['emu/boot_chain.py', '--isa', '../pi32v2-isa', '--serve'], { stdio: ['pipe', 'pipe', 'inherit'] });
let bad = 0;
const check = (ok, what) => { bad += !ok; console.log((ok ? 'ok    ' : 'FAIL  ') + what); };
let bars = [], call = '', text = '', timer = 0, strength = 0, gone = 0;
class Emu extends LineLink {
  constructor() {
    super();
    createInterface({ input: p.stdout }).on('line', l => {
      if (l.startsWith('#bar ')) {
        const was = call;
        [call, text, timer, strength] = l.slice(5).split('|');
        bars.push(l.slice(5));
        if (was && !call) gone++;
      } else if (l !== '.') this.gotText(l + '\n');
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
const until = async (f, ms) => { const t = await up(); while (!f() && await up() - t < ms) await idle(15); return f(); };
const key = async (k, ms = 70) => { await link.cmd(`key ${k} ${ms}`); await idle(50); };
const rx = async on => { p.stdin.write(`RX ${on}\n`); await idle(5); };
const home = async () => { for (let i = 0; i < 4 && !(await state()).includes('screen MAIN'); i++) await key('EXIT'); };
const open = async (name, tries) => {        // the menu remembers where it was: [sections down, rows down]
  let s;
  for (const [sec, row] of tries) {
    await home();
    await key('MENU');
    for (let i = 0; i < sec; i++) await key('DOWN');
    await key('MENU');
    for (let i = 0; i < Math.abs(row); i++) await key(row > 0 ? 'DOWN' : 'UP');
    await key('MENU');
    s = await state();
    if (s.includes('app ' + name)) break;
  }
  check(s.includes('app ' + name), 'open ' + name + ': ' + s);
};

const bk30 = async () => { const r = await link.cmd('bk 30'); return /(?:=|\s)\s*(?:0x)?0000\b/i.test(r.join(' ')) ? 0 : 1; };
const onShare = async n => { let s = 0; for (let i = 0; i < n; i++) { s += await bk30(); await idle(20); } return s / n; };
await link.cmd('ping');
console.log((await link.cmd('bk 30')).join(' '));
const set = {};
for (const s of (await readConf(link)).sections)
  for (const r of await readSection(link, s.id))
    set[r.name] = async (v, want) => check((await putSetting(link, r.id, v)).value === want, r.name + ' ' + want);
await set.SLEEP(1, '1 MIN');
const batt = async n => { p.stdin.write(`BATT ${n}
`); await idle(5); };
const asleep = async () => await onShare(60) < 0.35;
await batt(694);
await set['BAT SAVE'](0, 'OFF');
await home();
for (const on of [1, 0]) {
  await set['CHG SLEEP'](on, on ? 'ON' : 'OFF');
  await key('EXIT');
  check(!await asleep(), 'awake');
  await wait(68000);
  check(await asleep(), 'a minute: asleep');
  const t = await up();
  await batt(700);
  let ms = 0;
  while (!ms && await up() - t < 6000) {     // awake: the receiver on for longer than a listen window
    let n = 0;
    while (n < 12 && await bk30()) { n++; await idle(10); }
    if (n === 12) ms = await up() - t;
  }
  check(ms, 'the charger wakes it; seen awake after ' + ms + ' ms');
  if (on) {
    await wait(22000);
    check(await asleep(), 'asleep again soon, though charging');
    await batt(694);
    await wait(5000);
    check(await asleep(), 'unplugged: stays asleep');
  } else {
    await wait(100000);
    check(!await asleep(), 'CHG SLEEP off: awake while it charges');
    await batt(694);
    await wait(34000);
    check(await asleep(), 'unplugged: asleep');
  }
}
await set['CHG SLEEP'](1, 'ON');
for (const [name, tries] of [['TIMER', [[3, -5]]], ['SPECTRUM', [[0, 3], [0, 7], [3, 3]]]]) {
  await open(name, tries);
  check(await onShare(20) > 0.9, name + ': awake, the receiver is on');
  await wait(66000);
  const s = await onShare(60);
  check(s < 0.35, name + ': asleep, the receiver on ' + Math.round(s * 100) + ' % of the time');
  check((await state()).includes('app ' + name), 'the app is open');
  await rx(1);
  check(await until(() => call, 9000), 'a signal wakes it: ' + call);
  await rx(0);
  await until(() => !call, 9000);
  await wait(22000);
  const t = await onShare(60);
  check(t < 0.35, 'asleep again soon after it: ' + Math.round(t * 100) + ' %');
  await key('5');
  await wait(6000);
  check(await onShare(20) > 0.9 && (await state()).includes('app ' + name), 'a key: awake, in the app');
  await home();
}
p.stdin.write('QUIT\n');
p.kill();
console.log(bad ? bad + ' FAILED' : 'sleep_emu: all passed');
process.exit(bad ? 1 : 0);
