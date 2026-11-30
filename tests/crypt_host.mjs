// src/driver/crypt.c against node's own cryptography, and the RFCs' edge cases.   node tests/crypt_host.mjs
import { spawn, execFileSync } from 'node:child_process';
import { createInterface } from 'node:readline';
import { mkdirSync } from 'node:fs';
import { createHash, createHmac, createCipheriv, createPrivateKey, createPublicKey, diffieHellman, randomBytes, sign } from 'node:crypto';

mkdirSync('build/extra_host', { recursive: true });
const exe = 'build/extra_host/crypt_host.exe';
execFileSync('gcc', ['-std=c11', '-O1', '-Wall', '-Wextra', '-fsanitize=undefined', '-fsanitize-undefined-trap-on-error', '-Isrc', '-o', exe, 'tests/crypt_host.c'], { stdio: 'inherit' });
const p = spawn(exe, [], { stdio: ['pipe', 'pipe', 'inherit'] }), queue = [];
createInterface({ input: p.stdout }).on('line', l => queue.shift()(l.trim().split(' ')));
const h = b => b.length ? b.toString('hex') : '-';
const ask = (c, a = Buffer.alloc(0), b = Buffer.alloc(0), d = Buffer.alloc(0), n = 0) => new Promise(r => { queue.push(r); p.stdin.write(`${c} ${h(a)} ${h(b)} ${h(d)} ${n}\n`); });
let bad = 0;
const check = (ok, what) => { bad += !ok; console.log((ok ? 'ok    ' : 'FAIL  ') + what); };
const der = (head, k) => Buffer.concat([Buffer.from(head, 'hex'), k]);
const xpriv = k => createPrivateKey({ key: der('302e020100300506032b656e04220420', k), format: 'der', type: 'pkcs8' });
const xpub = k => createPublicKey({ key: der('302a300506032b656e032100', k), format: 'der', type: 'spki' });
const raw = k => createPublicKey(k).export({ format: 'der', type: 'spki' }).subarray(12);

let ok = 0;
for (let i = 0; i < 300; i++) {
  const a = randomBytes(i % 150), b = randomBytes(i * 7 % 140);
  ok += (await ask('h', a, b))[0] === createHash('sha256').update(a).update(b).digest('hex');
}
check(ok === 300, 'SHA-256: ' + ok);
ok = 0;
for (let i = 0; i < 200; i++) {
  const k = randomBytes(32), a = randomBytes(i % 100), b = randomBytes(i * 3 % 70);
  ok += (await ask('m', k, a, b))[0] === createHmac('sha256', k).update(a).update(b).digest('hex');
}
check(ok === 200, 'HMAC: ' + ok);
ok = 0;
for (let i = 0; i < 60; i++) {
  const k = randomBytes(32), o = randomBytes(32), pub = raw(xpriv(k)), theirs = raw(xpriv(o));
  const [f, mine] = await ask('x', k), [g, both] = await ask('x', k, theirs);
  ok += f === '1' && mine === pub.toString('hex') && g === '1' && both === diffieHellman({ privateKey: xpriv(k), publicKey: xpub(theirs) }).toString('hex');
}
check(ok === 60, 'X25519: ' + ok);
// RFC 7748, 5.2: one with the top bit set, and one round of the iteration
check((await ask('x', Buffer.from('4b66e9d4d1b4673c5ad22691957d6af5c11b6421e0ea01d42ca4169e7918ba0d', 'hex'), Buffer.from('e5210f12786811d3f4b7959d0538ae2c31dbe7106fc03c3efc4cd549c715a493', 'hex')))[1]
  === '95cbde9476e8907d7aade45cb4b873f88b595a68799fa152e6f8f7647aac7957', 'X25519, RFC 7748: the top bit');
let k = Buffer.alloc(32), u;
k[0] = 9; u = k;
for (let i = 0; i < 1000; i++) { const r = Buffer.from((await ask('x', k, u))[1], 'hex'); u = k; k = r; }
check(k.toString('hex') === '684cf59ba83309552800ef566f2f4d3c1c3887c49360e3875f2eb94d99532c51', 'X25519, RFC 7748: 1000 times');
// points of small order, also not reduced: refused
for (const b of ['00'.repeat(32), '01' + '00'.repeat(31), 'e0eb7a7c3b41b8ae1656e3faf19fc46ada098deb9c32b1fd866205165f49b800', '5f9c95bca3508c24b1d0b1559c83ef5b04445cc4581c8e86d8224eddd09f1157',
  'ec' + 'ff'.repeat(30) + '7f', 'ed' + 'ff'.repeat(30) + '7f', 'ee' + 'ff'.repeat(30) + '7f'])
  check((await ask('x', randomBytes(32), Buffer.from(b, 'hex')))[0] === '0', 'X25519 refuses ' + b.slice(0, 8));
ok = 0;
for (let i = 0; i < 300; i++) {
  const key = i === 7 ? Buffer.alloc(32) : randomBytes(32), ad = randomBytes(i % 5 ? i % 40 : 0), m = i % 11 ? randomBytes(i * 5 % 600) : Buffer.alloc(i, 255), n = i % 3 ? i : randomBytes(4).readUInt32LE();
  const iv = Buffer.alloc(12); iv.writeUInt32LE(n, 4);
  const c = createCipheriv('chacha20-poly1305', key, iv, { authTagLength: 16 });
  c.setAAD(ad, { plaintextLength: m.length });
  const want = Buffer.concat([c.update(m), c.final(), c.getAuthTag()]).toString('hex');
  const r = await ask('s', key, ad, m, n);
  ok += r[0] === want && r[1] === '1' && (m.length ? r[2] === m.toString('hex') && r[3] === '0' : r[2] === '0' || r[3] === '0');
}
check(ok === 300, 'ChaCha20-Poly1305: ' + ok);
ok = 0;
for (let i = 0; i < 24; i++) {
  const seed = randomBytes(32), m = randomBytes(i * 31 % 300);
  const priv = createPrivateKey({ key: der('302e020100300506032b657004220420', seed), format: 'der', type: 'pkcs8' });
  const r = await ask('e', seed, m);
  ok += r[0] === raw(priv).toString('hex') && r[1] === sign(null, m, priv).toString('hex') && r[2] === '1' && r[3] === '0';
}
check(ok === 24, 'Ed25519: ' + ok);
p.stdin.end();
console.log(bad ? bad + ' FAILED' : 'crypt_host: all passed');
process.exit(bad ? 1 : 0);
