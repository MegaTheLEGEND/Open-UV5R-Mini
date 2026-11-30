// Noise_XX_25519_ChaChaPoly_SHA256 and Bitchat's frames around it, on node's own cryptography: what tests/bitchat_host.mjs holds the
// app against. After the Noise specification, revision 34, and permissionlesstech/bitchat's source.
import { createHash, createHmac, createCipheriv, createDecipheriv, createPrivateKey, createPublicKey, diffieHellman, randomBytes } from 'node:crypto';

const sha = (...b) => { const h = createHash('sha256'); for (const x of b) h.update(x); return h.digest(); };
const mac = (k, ...b) => { const h = createHmac('sha256', k); for (const x of b) h.update(x); return h.digest(); };
const priv = k => createPrivateKey({ key: Buffer.concat([Buffer.from('302e020100300506032b656e04220420', 'hex'), k]), format: 'der', type: 'pkcs8' });
const pubk = k => createPublicKey({ key: Buffer.concat([Buffer.from('302a300506032b656e032100', 'hex'), k]), format: 'der', type: 'spki' });
export const makeKey = () => { const k = randomBytes(32); return { k, pub: createPublicKey(priv(k)).export({ format: 'der', type: 'spki' }).subarray(12) }; };
const dh = (k, p) => diffieHellman({ privateKey: priv(k.k), publicKey: pubk(p) });
const iv = n => { const b = Buffer.alloc(12); b.writeUInt32LE(n, 4); return b; };
const seal = (k, n, ad, m) => { const c = createCipheriv('chacha20-poly1305', k, iv(n), { authTagLength: 16 }); c.setAAD(ad, { plaintextLength: m.length }); return Buffer.concat([c.update(m), c.final(), c.getAuthTag()]); };
const open = (k, n, ad, m) => { const c = createDecipheriv('chacha20-poly1305', k, iv(n), { authTagLength: 16 }); c.setAAD(ad, { plaintextLength: m.length - 16 }); c.setAuthTag(m.subarray(-16)); return Buffer.concat([c.update(m.subarray(0, -16)), c.final()]); };
const NONE = Buffer.alloc(0);

export class Noise {
  constructor(s) { this.s = s; this.h = this.ck = Buffer.from('Noise_XX_25519_ChaChaPoly_SHA256'); this.k = null; this.n = 0; this.mix(NONE); this.e = makeKey(); }
  mix(b) { this.h = sha(this.h, b); }
  key(b) { const t = mac(this.ck, b), a = mac(t, Buffer.from([1])); this.k = mac(t, a, Buffer.from([2])); this.ck = a; this.n = 0; }
  enc(m) { const c = this.k ? seal(this.k, this.n++, this.h, m) : m; this.mix(c); return c; }
  dec(c) { const m = this.k ? open(this.k, this.n++, this.h, c) : c; this.mix(c); return m; }
  split(began) { const t = mac(this.ck, NONE), a = mac(t, Buffer.from([1])), b = mac(t, a, Buffer.from([2])); return { tx: began ? a : b, rx: began ? b : a, n: 0, seen: new Set() }; }
  one() { this.mix(this.e.pub); return Buffer.concat([this.e.pub, this.enc(NONE)]); }
  two(m) {
    this.re = m.subarray(0, 32); this.mix(this.re); this.dec(m.subarray(32));
    this.mix(this.e.pub);
    this.key(dh(this.e, this.re));
    const s = this.enc(this.s.pub);
    this.key(dh(this.s, this.re));
    return Buffer.concat([this.e.pub, s, this.enc(NONE)]);
  }
  three(m) {
    this.re = m.subarray(0, 32); this.mix(this.re);
    this.key(dh(this.e, this.re));
    this.rs = this.dec(m.subarray(32, 80));
    this.key(dh(this.e, this.rs));
    this.dec(m.subarray(80));
    const s = this.enc(this.s.pub);
    this.key(dh(this.s, this.re));
    return Buffer.concat([s, this.enc(NONE)]);
  }
  end(m) {
    this.rs = this.dec(m.subarray(0, 48));
    this.key(dh(this.e, this.rs));
    this.dec(m.subarray(48));
  }
}
export const idOf = pub => sha(pub).subarray(0, 8);
export const printOf = pub => sha(pub).toString('hex').toUpperCase();
export function sealed(t, plain, n = t.n++) { const b = Buffer.alloc(4); b.writeUInt32BE(n); return Buffer.concat([b, seal(t.tx, n, NONE, plain)]); }
export function opened(t, b) { const n = b.readUInt32BE(0); if (t.seen.has(n)) throw new Error('again'); t.seen.add(n); return open(t.rx, n, NONE, b.subarray(4)); }
export const textBody = (ref, text) => Buffer.concat([Buffer.from([1, 0, Buffer.byteLength(ref)]), Buffer.from(ref), Buffer.from([1, Buffer.byteLength(text)]), Buffer.from(text)]);
