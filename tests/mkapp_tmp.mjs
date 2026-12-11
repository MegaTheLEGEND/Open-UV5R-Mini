// Build our app for the radio's shelf (the run slot it is copied into) and make the external-flash image the updater reads.
import { readFileSync, mkdirSync } from 'node:fs';
import { gunzipSync } from 'node:zlib';
import { checkout, manifestOf, extImage } from './userbuild.mjs';
import { baseFS, compile, link } from '../web/lib/buildcore.js';
import { SDK_LIBS, BUILTINS } from '../web/lib/plan.js';
import { buildUser, complaints } from '../web/lib/userapp.js';
import { sourcesOf, joinFiles, splitFiles } from '../web/lib/appfiles.js';

const site = 'build/site';
const rd = p => new Uint8Array(readFileSync(`${site}/${p}`));
const module = await WebAssembly.compile(gunzipSync(rd('toolchain/llvm.wasm.gz')));
const inc = JSON.parse(readFileSync(`${site}/toolchain/clang-include.json`, 'utf8'));
const files = checkout();
const libs = { [SDK_LIBS[0]]: rd('sdk/cpu.a'), [SDK_LIBS[1]]: rd('sdk/media.a'), [SDK_LIBS[2]]: rd('sdk/btctrler.a'), [BUILTINS]: rd('toolchain/libclang_rt.builtins.a') };
const APP = process.env.APP_NAME || 'pager-decoder';
const man = manifestOf(APP);
const t = n => readFileSync(`${process.env.UV5R_APPS || 'E:/UV-5R-Mini-Apps'}/${APP}/${n}`, 'utf8').replace(/\r/g, '');
const code = joinFiles(splitFiles(`//@file ${man.sources[0]}\n` + man.sources.map(n => (n === man.sources[0] ? '' : `\n//@file ${n}\n`) + t(n)).join('')));

const have = { shelf: { run: 0x1E42000, len: 0x4000, free: 0x9B, of: 0xFF, max: 0x40, big: 0x1E54000, blen: 0xC000 }, mods: [], ext: [], all: [] };
let m = null;
const log = [];
const fs = baseFS({ ...files, ...libs, ...sourcesOf(code) }, inc);
try {
  m = await buildUser({
    files, code, have, mods: [], taken: [], log: l => log.push(l),
    compile: async job => compile(module, fs, job),
    link: async (plan, objs) => link(module, fs, plan, objs),
  });
} catch (e) {
  console.log('ERR', e.message);
}
for (const x of complaints(log)) console.log(`${x.kind}: ${x.file || ''}${x.line ? ':' + x.line : ''}: ${x.text}`);
if (!m) { console.log(log.join('\n').slice(0, 3000)); process.exit(1); }
const d = Buffer.from(m.data);
console.log(`${m.name}: ${d.length} bytes, runs at ${d.readUInt32LE(8).toString(16)}, data ${d.readUInt32LE(12).toString(16)}..${d.readUInt32LE(16).toString(16)} bss ${d.readUInt32LE(20).toString(16)}, id ${d[32]} flags ${d[33]} units ${d[34]}, ver ${d.readUInt16LE(4).toString(16)}, relocs ${d.readUInt16LE(42)}`);
mkdirSync('build/tmp', { recursive: true });
const file = extImage([{ ...m, id: Number(process.env.APP_ID || 30) }], 'build/tmp/pager_ext.bin');
console.log('shelf image', file);
