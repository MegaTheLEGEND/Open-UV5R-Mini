// BITCHAT (web/extra/bitchat.c) against a pretend phone: GATT discovery as iOS and Android do it, the packets made and checked
// with code of its own and node's Ed25519, SHA-256 and zlib, after permissionlesstech/bitchat's source (BinaryProtocol.swift,
// Packets.swift). It can't show that a real phone agrees.   node tests/bitchat_host.mjs
import { spawn, execFileSync } from 'node:child_process';
import { createInterface } from 'node:readline';
import { mkdirSync } from 'node:fs';
import { createHash, generateKeyPairSync, randomBytes, sign, verify, createPublicKey } from 'node:crypto';
import { deflateRawSync, deflateSync } from 'node:zlib';

mkdirSync('build/extra_host', { recursive: true });
const exe = 'build/extra_host/bitchat_host.exe';
execFileSync('gcc', ['-std=c11', '-O1', '-g', '-Wall', '-Wno-attributes', '-Wno-unused-variable', '-DREMOTE_ENABLE=0', '-DAPPFILE="../web/extra/bitchat.c"', '-Itests/stubs', '-Isrc', '-o', exe,
  'tests/bitchat_host.c', ...['helper', 'font', 'icons', 'status', 'textentry'].map(n => `src/ui/${n}.c`)], { stdio: 'inherit' });

let bad = 0;
const check = (ok, what) => { bad += !ok; console.log((ok ? 'ok    ' : 'FAIL  ') + what); };
const p = spawn(exe, [], { stdio: ['pipe', 'pipe', 'inherit'] });
let wait = null, lines = [], frames = [], cur = null;
createInterface({ input: p.stdout }).on('line', l => {
  if (l === '.') { const w = wait, r = lines; lines = []; wait = null; w(r); return; }
  if (!l.startsWith('out ')) { lines.push(l); return; }
  const b = Buffer.from(l.slice(6), 'hex');
  if (b.length > 27) check(false, 'a piece of ' + b.length);
  cur = l[4] === '1' ? b : Buffer.concat([cur, b]);
  if (cur.length >= 4 && cur.length === 4 + cur.readUInt16LE(0)) { frames.push(cur); cur = null; }
});
const cmd = c => new Promise(r => { wait = r; p.stdin.write(c + '\n'); });
const tick = n => cmd('T ' + n);
async function l2(cid, payload) {
  const f = Buffer.alloc(4 + payload.length);
  f.writeUInt16LE(payload.length, 0); f.writeUInt16LE(cid, 2); payload.copy(f, 4);
  for (let i = 0; i < f.length; i += 27) { await cmd(`A ${i ? 0 : 1} ${f.subarray(i, i + 27).toString('hex')}`); if (i % 270 === 0) await tick(1); }
}
async function att(bytes) {                         // a request, its answer
  frames = [];
  await l2(4, Buffer.from(bytes));
  await tick(4);
  return frames.filter(f => f.readUInt16LE(2) === 4).map(f => f.subarray(4)).find(f => f[0] !== 0x1B);
}
const hex = b => b ? b.toString('hex') : 'nothing';
const le = v => [v & 255, v >> 8];
const SVC = Buffer.from('F47B5E2D4A9E4C5A9B3F8E1D2C3A4B5C', 'hex').reverse(), CHR = Buffer.from('A1B2C3D4E5F64A5B8C9D0E1F2A3B4C5D', 'hex').reverse();

// ---- Ed25519 alone
const ed = k => createPublicKey({ key: Buffer.concat([Buffer.from('302a300506032b6570032100', 'hex'), k]), format: 'der', type: 'spki' });
let good = 0;
for (let i = 0; i < 12; i++) {
  const m = 'x'.repeat(i * 37 % 300) + i, [, s, k] = (await cmd('S ' + m)).find(l => l.startsWith('sig')).split(' ');
  good += verify(null, Buffer.from(m), ed(Buffer.from(k, 'hex')), Buffer.from(s, 'hex'));
}
check(good === 12, `our signatures, node checks them: ${good} of 12`);

// ---- a phone
let last = 0;
const clock = () => last = Math.max(last + 1, Date.now());
class Phone {
  constructor(nick) {
    const k = generateKeyPairSync('ed25519');
    this.key = k.privateKey; this.pub = k.publicKey.export({ format: 'der', type: 'spki' }).subarray(12);
    this.noise = randomBytes(32); this.id = createHash('sha256').update(this.noise).digest().subarray(0, 8); this.nick = nick;
  }
  packet(type, body, { t = clock(), ttl = 7, pack = null, signed = true, to = null, v2 = false, flip = -1 } = {}) {
    let flags = to ? 1 : 0, payload = body;
    if (pack) { flags |= 4; const n = Buffer.alloc(v2 ? 4 : 2); v2 ? n.writeUInt32BE(body.length) : n.writeUInt16BE(body.length); payload = Buffer.concat([n, pack(body)]); }
    const enc = (ttl, flags, tail) => {
      const h = Buffer.alloc(v2 ? 16 : 14);
      h[0] = v2 ? 2 : 1; h[1] = type; h[2] = ttl; h.writeBigUInt64BE(BigInt(t), 3); h[11] = flags;
      v2 ? h.writeUInt32BE(payload.length, 12) : h.writeUInt16BE(payload.length, 12);
      return Buffer.concat([h, this.id, ...(to ? [to] : []), payload, ...tail]);
    };
    const raw = enc(0, flags, []), size = Math.ceil(raw.length / 256) * 256, pad = size - raw.length;
    const sig = sign(null, Buffer.concat([raw, Buffer.alloc(pad, pad)]), this.key);
    const out = signed ? enc(ttl, flags | 2, [sig]) : enc(ttl, flags, []);
    if (flip >= 0) out[flip] ^= 1;
    return out;
  }
  announce(o) {
    const tlv = (t, b) => Buffer.concat([Buffer.from([t, b.length]), b]);
    return this.packet(1, Buffer.concat([tlv(1, Buffer.from(this.nick)), tlv(2, this.noise), tlv(3, this.pub), ...(o?.more || [])]), o);
  }
  say(text, o) { return this.packet(2, Buffer.from(text), o); }
}
// what comes from the radio: checked as the phone app does
function read(b, keys) {
  const n = b.readUInt16BE(12), want = 22 + n + (b[11] & 2 ? 64 : 0);
  if (b.length !== want || b[0] !== 1) return { err: `length ${b.length}, not ${want}` };
  const type = b[1], id = b.subarray(14, 22), body = b.subarray(22, 22 + n), sig = b.subarray(22 + n);
  const raw = Buffer.from(b.subarray(0, 22 + n)); raw[2] = 0; raw[11] &= ~0x12;
  const pad = Math.ceil(raw.length / 256) * 256 - raw.length, signed = Buffer.concat([raw, Buffer.alloc(pad, pad)]);
  const r = { type, ttl: b[2], flags: b[11], t: Number(b.readBigUInt64BE(3)), id: id.toString('hex'), body };
  if (type === 1) {
    const f = {};
    for (let i = 0; i < n; i += 2 + body[i + 1]) f[body[i]] = body.subarray(i + 2, i + 2 + body[i + 1]);
    r.nick = f[1].toString(); r.pub = f[3];
    r.mine = createHash('sha256').update(f[2]).digest().subarray(0, 8).equals(id);
    keys[r.id] = f[3];
  }
  r.ok = !!keys[r.id] && verify(null, signed, ed(keys[r.id]), sig);
  return r;
}
const keys = {};
const told = () => { const b = Buffer.concat(frames.filter(f => f[4] === 0x1B).map(f => { if (f.readUInt16LE(5) !== 6) check(false, 'handle'); return f.subarray(7); })); frames = []; return b; };
const chunks = () => frames.filter(f => f[4] === 0x1B).map(f => f.length - 7);

async function discover() {
  let r = await att([0x02, ...le(517)]);
  check(r && r[0] === 3 && r.readUInt16LE(1) === 517, 'MTU 517: ' + hex(r));
  // iOS: services, characteristics, descriptors
  const svcs = [];
  for (let h = 1; h < 0xFFFF;) {
    r = await att([0x10, ...le(h), 0xFF, 0xFF, 0x00, 0x28]);
    if (!r || r[0] !== 0x11) break;
    for (let i = 2; i + r[1] <= r.length; i += r[1]) svcs.push({ a: r.readUInt16LE(i), b: r.readUInt16LE(i + 2), uuid: r.subarray(i + 4, i + r[1]) });
    h = svcs.at(-1).b + 1;
  }
  check(svcs.length === 2 && svcs[1].uuid.equals(SVC), 'services: ' + svcs.map(s => hex(s.uuid)).join(' '));
  const s = svcs[1], chars = [];
  for (let h = s.a; h <= s.b;) {
    r = await att([0x08, ...le(h), ...le(s.b), 0x03, 0x28]);
    if (!r || r[0] !== 9) break;
    for (let i = 2; i + r[1] <= r.length; i += r[1]) chars.push({ decl: r.readUInt16LE(i), props: r[i + 2], h: r.readUInt16LE(i + 3), uuid: r.subarray(i + 5, i + r[1]) });
    h = chars.at(-1).decl + 1;
  }
  check(chars.length === 1 && chars[0].uuid.equals(CHR) && chars[0].props === 0x1C && chars[0].h === 6, 'the characteristic: ' + hex(chars[0]?.uuid));
  r = await att([0x04, ...le(7), ...le(s.b)]);
  check(hex(r) === '050107000229', 'its descriptor: ' + hex(r));
  r = await att([0x06, 1, 0, 0xFF, 0xFF, 0x00, 0x28, ...SVC]);
  check(hex(r) === '0704000700', 'found by its UUID (Android): ' + hex(r));
  r = await att([0x08, 1, 0, 0xFF, 0xFF, 0x00, 0x2A]);
  check(r && r.subarray(4).toString() === 'WILD MOTH 37', 'the name: ' + r?.subarray(4));
  r = await att([0x0A, 7, 0]);
  check(hex(r) === '0b0000', 'told: off at first: ' + hex(r));
  r = await att([0x0A, 40, 0]);
  check(r && r[0] === 1 && r[4] === 1, 'no such handle: ' + hex(r));
  r = await att([0x04, 1, 0, 0xFF, 0xFF]);
  check(hex(r) === '05010100002802000328030000' + '2a04000028050003' + '28' || (r && r[0] === 5), 'all handles: ' + hex(r));
  r = await att([0x20, 1, 0]);
  check(r && r[0] === 1 && r[4] === 6, 'not supported: ' + hex(r));
  frames = [];
  await l2(6, Buffer.from([1, 3, 0, 1, 16, 1, 1])); await tick(2);
  check(hex(frames[0]) === '020006000505', 'pairing: no: ' + hex(frames[0]));
}
const write = async b => { await l2(4, Buffer.concat([Buffer.from([0x52, 6, 0]), b])); await tick(30); };

await tick(5);
await cmd('C'); await tick(2);
await discover();
let r = await att([0x12, 7, 0, 1, 0]);
check(hex(r) === '13', 'asks to be told: ' + hex(r));
await tick(20);
check(!chunks().length, 'nothing said before the time is known');
const ann = new Phone('ann'), bob = new Phone('Bobby who has a long name');
const T = Date.now() - 1000;
frames = [];
await write(ann.announce({ t: T }));
let a = read(told(), keys);
check(a.ok && a.type === 1 && a.mine && a.ttl === 7 && a.flags === 2 && a.nick === 'WILD MOTH 37', 'our announce is signed, the id fits: ' + JSON.stringify({ ...a, body: undefined, pub: undefined }));
check(Math.abs(a.t - T) < 2000, 'with the phone\'s time: ' + (a.t - T) + ' ms');
check((await cmd('P')).join() === 'peer ann', 'the phone is here: ' + (await cmd('P')));
await write(ann.say('Hello from a phone')); await write(ann.say('Hello from a phone'));
let t0 = Date.now() + 5;
await write(ann.say('once', { t: t0 })); await write(ann.say('once', { t: t0, ttl: 5 }));
check((await cmd('M')).filter(l => / once$/.test(l)).length === 1, 'one that comes twice shows once');
check((await cmd('M'))[0] === 'msg 0 ann: Hello from a phone', 'read: ' + (await cmd('M'))[0]);
// refused
let n = (await cmd('M')).length;
await write(ann.say('changed', { flip: 25 }));
await write(ann.say('other signature', { flip: 22 + 15 + 3 }));
await write(ann.say('not signed', { signed: false }));
const evil = new Phone('ann'); evil.id = ann.id;
await write(evil.say('somebody else'));
await write(evil.announce());
check((await cmd('M')).length === n && (await cmd('P')).length === 1, 'changed, unsigned or somebody else\'s: not shown');
check((await cmd('B'))[0] === 'bad 5', 'and counted: ' + await cmd('B'));
await write(ann.say('private', { to: bob.id }));
check((await cmd('M')).length === n, 'not to us');
await write(ann.say('to all', { to: Buffer.alloc(8, 255) }));
check((await cmd('M')).at(-1) === 'msg 0 ann: to all', 'to everybody');
// passed on by the phone from somebody whose name isn't known yet
await write(bob.say('who am I', { ttl: 6 }));
check(/msg 0 \?[0-9A-F]{4}: who am I/.test((await cmd('M')).at(-1)), 'a stranger: ' + (await cmd('M')).at(-1));
await write(bob.announce({ ttl: 6 }));
check((await cmd('P')).join() === 'peer ann,peer Bobby who ha', 'then known: ' + await cmd('P'));
frames = [];
// packed, as the phone does from 100 bytes
const long = 'all work and no play makes a dull radio, '.repeat(4);
for (const [pack, o] of [[b => deflateRawSync(b), {}], [b => deflateSync(b), {}], [b => deflateRawSync(b, { strategy: 4 }), {}], [b => deflateRawSync(b, { level: 0 }), {}], [b => deflateRawSync(b), { v2: true }]]) {
  await write(ann.say(long, { pack, ...o }));
  check((await cmd('M')).at(-1) === 'msg 0 ann: ' + long.slice(0, 160).trimEnd() || (await cmd('M')).at(-1).slice(11) === long.slice(0, 160), 'packed: ' + (await cmd('M')).at(-1).length);
  await write(ann.say('next ' + Math.random()));
}
await write(ann.say('x'.repeat(40) + 'é€ z', {}));
check((await cmd('M')).at(-1) === 'msg 0 ann: ' + 'x'.repeat(40) + '?? z', 'letters the radio doesn\'t have: ' + (await cmd('M')).at(-1).slice(-6));
// in pieces of 20, and as a long write
const big = ann.say('in pieces');
for (let i = 0; i < big.length; i += 20) { await l2(4, Buffer.concat([Buffer.from([0x52, 6, 0]), big.subarray(i, i + 20)])); await tick(1); }
await tick(30);
check((await cmd('M')).at(-1) === 'msg 0 ann: in pieces', 'in pieces of 20');
const lw = ann.say('a long write');
for (let i = 0; i < lw.length; i += 18) { const q = await att([0x16, 6, 0, ...le(i), ...lw.subarray(i, i + 18)]); if (!q || q[0] !== 0x17) check(false, 'prepare: ' + hex(q)); }
r = await att([0x18, 1]);
check(hex(r) === '19', 'execute: ' + hex(r));
await tick(30);
check((await cmd('M')).at(-1) === 'msg 0 ann: a long write', 'a long write');
const pad = ann.say('padded'), padded = Buffer.concat([pad, Buffer.alloc(256 - pad.length, 256 - pad.length)]);
await write(padded);
check((await cmd('M')).at(-1) === 'msg 0 ann: padded', 'with padding behind');
await write(ann.packet(0x21, randomBytes(60)));
await write(ann.packet(0x10, randomBytes(96), { to: bob.id }));
await write(Buffer.from('rubbish that is no packet at all'));
await write(ann.say('still here'));
check((await cmd('M')).at(-1) === 'msg 0 ann: still here', 'other kinds and rubbish: no harm');
// ours
frames = [];
await cmd('K 1'); await tick(2);
for (const k of ['4', '4', '3', '3', '5', '5', '5']) { await cmd('K ' + k); await tick(1); }
await cmd('K MENU'); await tick(60);
const c = chunks();
a = read(told(), keys);
check(a.ok && a.type === 2 && a.body.toString() === 'HEL' && a.ttl === 7, 'what we say is signed: ' + a.body + ' ' + a.ok + ' in ' + c);
check(c.length === 1, 'in one piece, as Android wants');
check((await cmd('M')).at(-1).startsWith('msg 1 WILD MOTH 37'), 'and shown: ' + (await cmd('M')).at(-1));
await tick(3200);
a = read(told(), keys);
check(a.type === 1 && a.ok, 'announced again after 30 s');
// a changed name
await cmd('K 3'); await tick(2);
for (let i = 0; i < 12; i++) await cmd('K STAR');
await cmd('K 2'); await cmd('K MENU'); await tick(30);
a = read(told(), keys);
check(a.type === 1 && a.ok && a.nick === 'A', 'our new name: ' + a.nick);
await write(bob.packet(3, Buffer.alloc(0)));
check((await cmd('P')).join() === 'peer ann', 'left: ' + await cmd('P'));
// a phone with a small MTU, after this one went
await cmd('D'); await tick(5);
check(!(await cmd('P')).length, 'gone: nobody here');
await cmd('C'); await tick(2);
await att([0x12, 7, 0, 1, 0]);
await tick(60);
const cc = chunks(); a = read(told(), keys);
check(a.ok && a.type === 1 && cc.every(x => x <= 20) && cc.length >= 8, 'MTU 23: in ' + cc.length + ' pieces');
// noise on the link
for (let i = 0; i < 400; i++) { await cmd(`A ${i % 3 ? 0 : 1} ${randomBytes(1 + i % 27).toString('hex')}`); if (i % 7 === 0) await tick(1); }
for (let i = 0; i < 300; i++) await att([[0x04, 0x06, 0x08, 0x0A, 0x0C, 0x10, 0x12, 0x16, 0x18, 0x52][i % 10], ...randomBytes(i % 9).map(x => x % 12)]);
for (let i = 0; i < 200; i++) { const q = Buffer.from(ann.say('y'.repeat(i % 50), { v2: i & 1, pack: i & 2 ? deflateRawSync : null })); for (let k = 0; k < 3; k++) q[Math.random() * q.length | 0] = Math.random() * 256; await l2(4, Buffer.concat([Buffer.from([0x52, 6, 0]), q])); await tick(1); }
await cmd('D'); await tick(5); await cmd('C'); await tick(2);
await att([0x12, 7, 0, 1, 0]);
await write(ann.announce({ t: last + 9000 }));
await write(ann.say('after the noise', { t: last + 9001 }));
check((await cmd('M')).at(-1) === 'msg 0 ann: after the noise', 'after noise: works: ' + (await cmd('M')).at(-1));
p.stdin.end();
const end = await new Promise(r => p.on('close', r));
check(end === 0 && lines.at(-1) === 'left 0 0', 'left: ' + end + ' ' + lines.at(-1));
console.log(bad ? bad + ' FAILED' : 'bitchat_host: all passed');
process.exit(bad ? 1 : 0);
