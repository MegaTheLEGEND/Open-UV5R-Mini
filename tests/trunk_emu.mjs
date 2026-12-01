// The TRUNK app (UV-5R-Mini-Apps) as compiled for the radio, in the emulator: opened from a key, a control channel typed, P25 frames
// given to the modem as it would find them (build/host/p25_air.bin, made by tests/p25_host.py): the calls are on the screen.
//   python tests/p25_host.py; node tests/trunk_emu.mjs   (needs build/site)
import { readFileSync } from 'node:fs';
import { spawn } from 'node:child_process';
import { createInterface } from 'node:readline';
import { LineLink } from '../web/lib/remote.js';
import { readConf, readSection, readOptions, putSetting } from '../web/lib/settings.js';
import { buildExtra, extImage } from './userbuild.mjs';

let bad = 0;
const check = (ok, what) => { bad += !ok; console.log((ok ? 'ok    ' : 'FAIL  ') + what); };
const b = await buildExtra('trunk'), texts = [], heard = new Set();
const q = spawn('python', ['emu/boot_chain.py', '--isa', '../pi32v2-isa', '--serve', '--texts', '--ext', extImage([b], 'build/tmp/trunk_ext.bin')], { stdio: ['pipe', 'pipe', 'inherit'] });
const e = new LineLink();
createInterface({ input: q.stdout }).on('line', s => {
  if (/OUTSIDE/.test(s)) check(false, s);
  if (s.startsWith('#text ')) { const t = s.split(' ').slice(3).join(' ').trim(); texts.push(t); heard.add(t); } else if (s !== '.' && s[0] !== '#') e.gotText(s + '\n');
});
e.write = async x => { q.stdin.write(new TextDecoder().decode(x).replace(/\r\n/, '\n') + '\n\n'); };
const cmd = c => e.cmd(c, 300000), key = async k => { await cmd(`key ${k} 70`); for (let i = 0; i < 80; i++) await cmd('ping'); };
const all = [];
for (const s of (await readConf({ cmd })).sections) all.push(...await readSection({ cmd }, s.id));
const row = all.find(x => x.name === 'LAMP PRESS');
await putSetting({ cmd }, row.id, (await readOptions({ cmd }, row)).indexOf('TRUNK'));
await key('LAMP');
check((await cmd('state'))[0].includes('app TRUNK '), 'opens');
for (const k of ['8', '5', '1', '5', 'MENU']) await key(k);
check([...heard].some(t => /^TRY \d+\/120/.test(t)), 'searches: ' + [...heard].filter(t => /TRY/.test(t)).slice(-1));
q.stdin.write('FSK ' + readFileSync('build/host/p25_air.bin').subarray(0, 2000).toString('hex') + '\n');
for (let i = 0; i < 12 && ![...heard].some(t => /^SYS/.test(t)); i++) for (let k = 0; k < 60; k++) await cmd('ping');
for (let k = 0; k < 120; k++) await cmd('ping');
for (const w of [/^SYS 123 SITE 1-9/, /^OK [1-9]\d* BAD 0/, /1001 +851\.0375/, /1002 +851\.0500/, /1003 +851\.0625/, /1004 +851\.0750/])
  check([...heard].some(t => w.test(t)), String(w));
console.log('      ' + [...heard].filter(t => /^(SYS|OK|>|\d{4} )/.test(t)).slice(-12).join(' | '));
await key('EXIT');
check(!/app TRUNK/.test((await cmd('state'))[0]), 'EXIT: gone');
q.kill();
console.log(bad ? bad + ' FAILED' : 'trunk_emu: all passed');
process.exit(bad ? 1 : 0);
