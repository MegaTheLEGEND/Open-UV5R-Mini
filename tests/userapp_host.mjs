// Apps of people's own (web/lib/userapp.js): the examples built with the site's WebAssembly toolchain as the page does it, what
// goes wrong said clearly, and the places they get. With --emu: HELLO put into the built image in the emulator and used.
//   node tests/userapp_host.mjs [--site build/site] [--emu]
import { mkdirSync, readFileSync, readdirSync, statSync, writeFileSync } from 'node:fs';
import { createCipheriv, createHash, createHmac, createPrivateKey, createPublicKey, diffieHellman, sign } from 'node:crypto';
import { gunzipSync } from 'node:zlib';
import { spawn } from 'node:child_process';
import { createInterface } from 'node:readline';
import { baseFS, compile, link } from '../web/lib/buildcore.js';
import { SDK_LIBS, BUILTINS } from '../web/lib/plan.js';
import { makeRoom, hasNeeds, buildUser, place, pickId, siteSlots, versionOf, nameOf, complaints, unitsOf, SRC } from '../web/lib/userapp.js';
import { readConf, readSection, readOptions, putSetting } from '../web/lib/settings.js';
import { APPS } from '../web/lib/appinfo.js';
import { EXTRA as LISTED } from '../web/lib/extra.js';
import { MODULES, UNIT, roomOf, crc32 } from '../web/lib/patch.js';

let bad = 0;
const check = (ok, what) => { bad += !ok; console.log((ok ? 'ok    ' : 'FAIL  ') + what); };
const site = process.argv.includes('--site') ? process.argv[process.argv.indexOf('--site') + 1] : 'build/site';
const rd = p => new Uint8Array(readFileSync(`${site}/${p}`));
const module = await WebAssembly.compile(gunzipSync(rd('toolchain/llvm.wasm.gz')));
const inc = JSON.parse(readFileSync(`${site}/toolchain/clang-include.json`, 'utf8'));

// this checkout's sources, as mksite.py takes them
const files = {};
const walk = d => { for (const n of readdirSync(d)) { const p = `${d}/${n}`; if (statSync(p).isDirectory()) walk(p); else if (/\.(c|h|S|s|ld|inc|mk)$/.test(n)) files[p] = readFileSync(p, 'utf8').replace(/\r/g, ''); } };
walk('src');
for (const n of readdirSync('.')) if (n === 'Makefile' || n.endsWith('.mk')) files[n] = readFileSync(n, 'utf8').replace(/\r/g, '');
const libs = { [SDK_LIBS[0]]: 1, [SDK_LIBS[1]]: 1, [SDK_LIBS[2]]: 1, [BUILTINS]: rd('toolchain/libclang_rt.builtins.a') };
for (const k of SDK_LIBS) libs[k] = new Uint8Array(0);

async function make(code, mods = null, taken = []) {
  const fs = baseFS({ ...files, ...libs, [SRC]: code }, inc), log = [];
  try {
    const m = await buildUser({ files, code, mods, taken, log: l => log.push(l),
      compile: async job => compile(module, fs, job), link: async (plan, objs) => link(module, fs, plan, objs) });
    return { m, log };
  } catch (e) { return { err: e.message, log }; }
}
const EXTRA = readdirSync('web/extra').filter(n => n.endsWith('.c')).map(n => n.slice(0, -2));
const ex = n => readFileSync(`web/${EXTRA.includes(n) ? 'extra' : 'examples'}/${n}.c`, 'utf8');
const hello = ex('hello');

const built = {};
for (const n of ['hello', 'dice', 'watch']) {
  const r = built[n] = await make(ex(n));
  check(r.m && r.m.name === n.toUpperCase() && r.m.id === 30 && r.m.ver === 0x100 && !complaints(r.log).length, `${n}: ${r.m ? r.m.size + ' bytes at ' + r.m.at.toString(16) : r.err + '\n' + r.log.join('\n')}`);
}
check([...LISTED].sort().join() === [...EXTRA].sort().join() && new Set(EXTRA.map(n => nameOf(ex(n)))).size === EXTRA.length, 'web/lib/extra.js lists every file of web/extra, names differ');
for (const n of EXTRA) {
  const r = built[n] = await make(ex(n), null, APPS.map(a => a.name));
  check(r.m && !r.log.some(l => /warning:/.test(l)), `${n}: ${r.m ? `${r.m.name}, ${r.m.size} bytes` : r.err}${r.log.length ? ' ' + r.log.join(' | ') : ''}`);
}
const slots = siteSlots(files);
check(slots.length > 25 && built.hello.m && !built.hello.m.over.length, 'HELLO is in no site app\'s place');

// what goes wrong
let r = await make(hello.replace('s_count++;', 's_count++'));
check(r.err && complaints(r.log).some(c => c.kind === 'error' && c.line === 24), 'a missing ; is found: ' + JSON.stringify(complaints(r.log)[0]));
r = await make(hello.replace('RADIO_Beep(1000, 100);', 'FLASH_Erase4K(0);').replace('#define', 'uint32_t FLASH_Erase4K(uint32_t a);\n#define'));
check(r.err && r.log.some(l => /FLASH_Erase4K: apps can't/.test(l)), 'a function apps don\'t have: ' + r.log.find(l => /FLASH_Erase4K/.test(l)));
r = await make(hello.replace('static int  s_count;', 'static int s_count; static volatile uint8_t big[4000];').replace('s_count++;', 's_count++, big[s_count & 1023]++;'));
check(r.err && r.log.some(l => /1536 bytes/.test(l)), 'too much RAM: ' + r.log.join(' | ').slice(0, 120));
r = await make(hello.replace('USER_APP("HELLO"', 'USER_APP("A NAME FAR TOO LONG"'));
check(r.err, 'a long name: ' + r.err);
r = await make(hello.replace(/USER_APP\([^;]*;/, ''));
check(/USER_APP/.test(r.err), 'no USER_APP: ' + r.err);
r = await make(hello, null, ['HELLO']);
check(/already/.test(r.err), 'a site app\'s name: ' + r.err);
r = await make(hello.replace('s_count++;', 's_count = s_count * 1.5 + 1;').replace('s_count--;', 's_count = (int)((uint64_t)s_count * gAppsUptimeMs / 7u);'));
check(r.m, 'floating point and 64 bits: ' + (r.err ? r.err + r.log.join('\n') : r.m.size + ' bytes'));
r = await make(hello.replace('static bool s_redraw;', 'static bool s_redraw; static const uint8_t pad[3000] = { [2999] = 1 };').replace('s_count++;', 's_count += pad[(uint32_t)s_count % 3000u];'));
check(r.m && unitsOf(r.m.size) === 2 && !((r.m.at - MODULES) / UNIT & 1), 'a bigger one: whole sectors: ' + (r.err || r.m.size + ' at ' + r.m.at.toString(16)));
check(versionOf('x\n#define APP_VERSION "2.13"') === 0x20D && versionOf('') === 0x100, 'APP_VERSION');
check(hasNeeds(files, '#define APP_NEEDS "BT_AclSend"') && !hasNeeds(files, '#define APP_NEEDS "BT_NoSuch"') && hasNeeds(files, ''), 'APP_NEEDS');
check(nameOf('// USER_APP("NO", \nUSER_APP("YES", a)') === 'YES', 'the name, not in a comment');

// places: every site app in the radio, then people's own
const all = slots.map(s => ({ at: s.at, id: s.id, size: s.units * UNIT, name: 'X' + s.id }));
let mods = all.slice(), n = 0;
for (; ; n++) {
  const at = place(mods, 1, slots);
  if (at === null) break;
  check(!mods.some(m => m.at < at + UNIT && at < m.at + roomOf(m.size)), `with all ${all.length} site apps in: one more at ${at.toString(16)}`);
  mods.push({ at, id: 30 + n, size: 100, name: 'OWN' + n });
}
console.log(`      ${n} small app(s) fit beside all of the site's`);
check(n >= 1, 'at least one');
check(place(mods, 4, slots) === null, 'no room: none');
check(place(mods.filter(m => m.id !== 6), 4, slots) !== null, 'APRS out: room again');
const def = slots.filter(s => !s.off).map(s => ({ at: s.at, id: s.id, size: s.units * UNIT, name: 'X' + s.id }));
const pads = []; for (let at = 0x1E43800; at < 0x1E46000; at += UNIT) pads.push({ at, id: 30, size: 9, name: 'A' });
check(slots.filter(s => s.off).length >= 1 && place(def, 6, slots) === 0x1E44000 && slots.find(s => s.at === place([...def, ...pads], 1, slots))?.off, 'the next one where an app sits that is off by default, 12 KB in one piece without it');
mods = [{ at: MODULES, id: 30, size: 900, name: 'HELLO' }];
check(pickId(mods, 'HELLO').id === 30 && pickId(mods, 'OTHER').id === 31 && place(mods, 1, slots, mods[0]) === MODULES, 'the same app again: its id and place');
check(place([...mods, { at: MODULES + UNIT, id: 1, size: 800, name: 'B' }], 2, slots, mods[0]) !== MODULES, 'grown: another place');

if (process.argv.includes('--emu') && built.hello.m) {
  const { LineLink } = await import('../web/lib/remote.js');
  const { radioInfo, askRadio, waitMenu, install } = await import('../web/lib/updater.js');
  const p = spawn('python', ['emu/boot_chain.py', '--isa', '../pi32v2-isa', '--serve'], { stdio: ['pipe', 'pipe', 'inherit'] });
  let ended = false;
  p.on('exit', () => { ended = true; });
  class Emu extends LineLink {
    constructor() { super(); createInterface({ input: p.stdout }).on('line', l => { if (l !== '.' && l[0] !== '#') this.gotText(l + '\n'); }); }
    async write(b) { const t = new TextDecoder().decode(b).replace(/\r\n/, '\n'); p.stdin.write(t + '\n\n' + (t.startsWith('!up state') ? 'KEY 5\n' + '\n'.repeat(30) : '')); }
    cmd(c) { return super.cmd(c, 300000); }
  }
  mkdirSync('build/tmp', { recursive: true });
  const l = new Emu();
  let have = await radioInfo(l);
  const g = await make(hello, have.mods), m = g.m;
  check(m && !have.mods.some(x => x.at < m.at + m.room && m.at < x.at + roomOf(x.size)), `for this radio: at ${m?.at.toString(16)}, id ${m?.id}`);
  await askRadio(l, false, 1, m.name, ['YOUR OWN APP']);
  check(await waitMenu(l) === 'go', 'the question on the radio, MENU pressed');
  const line = l.cmd.bind(l);
  l.cmd = async c => c === 'up done' ? [] : line(c);      // look before the restart
  await install(l, have, null, { system: false, mods: [m], log: t => console.log('      ' + t) });
  l.cmd = line;
  const now = await radioInfo(l), own = now.mods.find(x => x.at === m.at);
  check(have.mods.every(x => now.mods.some(y => y.at === x.at && y.crc === x.crc)) && !own, 'written; every other app is as it was (a new app shows after the restart)');
  p.stdin.write('QUIT\n');
  p.kill();

  // after a restart, all used: the compiled code runs against the system's table of functions
  for (const [n, presses] of [['hello', ['UP', 'UP', 'DOWN', 'MENU']], ['dice', ['MENU', 'MENU']], ['watch', ['1']],
    ['glass', ['2', 'UP', '*', '#']], ['level', ['1', '2', 'MENU']], ['sat', ['UP', '#', 'MENU', '3', 'MENU']], ['mdcid', ['UP', '#']],
    ['tonecall', ['1', '4', 'UP']], ['metronome', ['UP', 'MENU', '3']], ['calc', ['1', '2', 'UP', '3', 'MENU', '#']], ['mines', ['5', '4', '0', '5']], ['bitchat', ['3', 'EXIT', '2', 'EXIT', '1', '2', 'EXIT']], ['crypt', ['5']]]) {
    if (process.env.ONLY && process.env.ONLY !== n) continue;
    let code = n === 'crypt' ? readFileSync('tests/crypt_app.c', 'utf8') : ex(n);
    const heard = [];
    let g = await make(code, have.mods), with_ = have.mods, gone = [];
    if (/no room/.test(g.err)) {                   // as the message says: delete those
      gone = makeRoom(with_, unitsOf(13000));
      check(gone.length && g.err.includes(gone.join(' and ')), g.err);
      with_ = with_.filter(x => !gone.includes(x.name));
      g = await make(code, with_);
    }
    if (!g.m) { check(false, n + ': ' + g.err + ' ' + g.log.join(' | ')); continue; }
    const b = g.m;
    writeFileSync('build/tmp/own.bin', b.data);
    const q = spawn('python', ['emu/boot_chain.py', '--isa', '../pi32v2-isa', '--serve', '--add', `${b.at.toString(16)}=build/tmp/own.bin`], { stdio: ['pipe', 'pipe', 'inherit'] });
    const e = new LineLink();
    createInterface({ input: q.stdout }).on('line', s => { if (/@sig/.test(s)) heard.push(s.slice(s.indexOf('@sig') + 5).trim()); if (s !== '.' && s[0] !== '#') e.gotText(s + '\n'); });
    e.write = async x => { q.stdin.write(new TextDecoder().decode(x).replace(/\r\n/, '\n') + '\n\n'); };
    const cmd = c => e.cmd(c, 300000), state = async () => (await cmd('state'))[0];
    const key = async k => { await cmd(`key ${k} 70`); for (let i = 0; i < 80; i++) await cmd('ping'); };
    const got = (await radioInfo({ cmd: c => cmd(c) })).mods.find(x => x.id === 30);
    check(got && got.name === b.name && got.crc === crc32(b.data) && got.ver === b.ver, `${n}: in the radio after a restart`);
    const all = [];                          // as BUTTON MAP knows it: a key opens it
    for (const s of (await readConf({ cmd })).sections) all.push(...await readSection({ cmd }, s.id));
    const row = all.find(x => x.name === 'LAMP PRESS'), opts = await readOptions({ cmd }, row);
    await putSetting({ cmd }, row.id, opts.indexOf(b.name));
    await key('LAMP');
    check((await state()).includes('app ' + b.name.replace(/ /g, '_') + ' '), `${n}: opens: ` + await state());
    if (n === 'crypt') {                            // the system's cryptography as compiled for the radio, said on the cable
      const der = (h, k) => Buffer.concat([Buffer.from(h, 'hex'), k]), K7 = Buffer.alloc(32, 7), K9 = Buffer.alloc(32, 9);
      const xk = k => createPrivateKey({ key: der('302e020100300506032b656e04220420', k), format: 'der', type: 'pkcs8' });
      const sig = sign(null, Buffer.from('a message'), createPrivateKey({ key: der('302e020100300506032b657004220420', K7), format: 'der', type: 'pkcs8' })).toString('hex');
      const iv = Buffer.alloc(12); iv[4] = 5;
      const c = createCipheriv('chacha20-poly1305', K7, iv, { authTagLength: 16 });
      c.setAAD(Buffer.from('ad'), { plaintextLength: 9 });
      const box = Buffer.concat([c.update('a message'), c.final(), c.getAuthTag()]).toString('hex');
      const all = heard.join(' ').toLowerCase();
      for (const [what, w] of [['Ed25519: signs', sig], ['and checks', 'check 1 0'], ['X25519: the key', createPublicKey(xk(K7)).export({ format: 'der', type: 'spki' }).subarray(12).toString('hex')],
        ['X25519: shared', diffieHellman({ privateKey: xk(K7), publicKey: createPublicKey(xk(K9)) }).toString('hex')], ['SHA-256', createHash('sha256').update('a message').digest('hex')],
        ['HMAC', createHmac('sha256', K7).update('a message').digest('hex')], ['ChaCha20-Poly1305', box], ['and opens', 'open 1 0']])
        check(all.replace(/ /g, '').includes(w.replace(/ /g, '')), `${n}: ${what}`);
    }
    for (const k of presses) await key(k);
    check((await state()).includes('app ' + b.name.replace(/ /g, '_') + ' '), `${n}: keys`);
    await key('EXIT');
    if ((await state()).includes('app ' + b.name.replace(/ /g, '_') + ' ')) await key('EXIT');          // the first one stopped something
    check((await state()).includes('screen MAIN') || (await state()).includes('screen MENU'), `${n}: EXIT leaves: ` + await state());
    q.kill();
  }
}
console.log(bad ? bad + ' FAILED' : 'userapp_host: all passed');
process.exit(bad ? 1 : 0);
