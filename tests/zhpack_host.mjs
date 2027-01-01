// The Chinese font pack the Apps page installs (web/lib/zhpack.js over web/fonts/zh.bin).  node tests/zhpack_host.mjs
import { readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { dirname, join } from 'node:path';
import { checkZhPack, loadZhPack, ZH_PACK } from '../web/lib/zhpack.js';
import { crc32 } from '../web/lib/patch.js';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const file = readFileSync(join(root, 'web', 'fonts', 'zh.bin'));
let bad = 0;
const is = (got, want, what) => { const ok = JSON.stringify(got) === JSON.stringify(want); bad += !ok; console.log(ok ? 'ok   ' : 'FAIL ', what, ok ? '' : JSON.stringify(got)); };
const throws = async (fn, re, what) => { let got = ''; try { await fn(); } catch (e) { got = e.message; } is(re.test(got), true, what + (got ? ' (' + got + ')' : '')); };

const data = new Uint8Array(file);
is(data.length, ZH_PACK.size, 'the file is the size ZH_PACK says');
is(checkZhPack(data), 2515, 'a good pack: its glyph count');
const app = await loadZhPack('https://x/', async u => ({ ok: u === 'https://x/' + ZH_PACK.file, arrayBuffer: async () => data.buffer.slice(data.byteOffset, data.byteOffset + data.byteLength) }));
is([app.name, app.ext, app.id, app.ver, app.size, app.sectors], ['ZH FONT', true, 63, 0x100, 48306, 14], 'the app install() takes (12 image sectors + 2 data)');
is(app.crc, crc32(data), 'its CRC is the image\'s');
is([app.api >>> 16, app.api & 0xffff], [1, 0], 'it needs API 1.0 only');

await throws(() => checkZhPack(data.slice(0, data.length - 1)), /cut short|not a font pack/, 'a short file');
const cut = data.slice(0, 1000); cut[13] = 0xe8; cut[14] = 0x03;   // size field says 1000
await throws(() => checkZhPack(cut), /damaged|cut short|not a font pack/, 'a pack cut off at a glyph');
const head = data.slice(); head[0x6a] ^= 1;
await throws(() => checkZhPack(head), /damaged/, 'a damaged pack header');
const other = data.slice(); other[32] = 12;
await throws(() => checkZhPack(other), /not the Chinese font pack/, 'another app of the shelf');
const big = new Uint8Array(ZH_PACK.maxBytes + 1); big.set(data);
await throws(() => checkZhPack(big), /at most 49152/, 'bigger than the shelf\'s one piece');
await throws(() => loadZhPack('https://x/', async () => ({ ok: false, status: 404 })), /fonts\/zh\.bin: 404/, 'a missing file');
console.log(bad ? bad + ' FAILED' : 'zhpack_host: all passed');
process.exit(bad ? 1 : 0);
