// Build PAGER (UV-5R-Mini-Apps/pager-decoder) the way the site does, but as its check code (headers included) proves.
import { readFileSync, writeFileSync, mkdirSync } from 'node:fs';
import { gunzipSync } from 'node:zlib';
import { checkout, manifestOf } from './userbuild.mjs';
import { baseFS, compile, link } from '../web/lib/buildcore.js';
import { SDK_LIBS, BUILTINS } from '../web/lib/plan.js';
import { buildUser, complaints, sourcesOf } from '../web/lib/userapp.js';

const site = 'build/site';
const rd = p => new Uint8Array(readFileSync(`${site}/${p}`));
const module = await WebAssembly.compile(gunzipSync(rd('toolchain/llvm.wasm.gz')));
const inc = JSON.parse(readFileSync(`${site}/toolchain/clang-include.json`, 'utf8'));
const files = checkout();
const libs = { [SDK_LIBS[0]]: rd('sdk/cpu.a'), [SDK_LIBS[1]]: rd('sdk/media.a'), [SDK_LIBS[2]]: rd('sdk/btctrler.a'), [BUILTINS]: rd('toolchain/libclang_rt.builtins.a') };
const log = [];
const APP = process.env.APP_NAME || 'pager-decoder';
const man = manifestOf(APP);
const t = name => readFileSync(`${process.env.UV5R_APPS || 'E:/UV-5R-Mini-Apps'}/${APP}/${name}`, 'utf8').replace(/\r/g, '');
// as the site's apps/index.json holds them: one text of the files, each after "//@file name"
const code = `//@file ${man.sources[0]}\n` + man.sources.map(n => (n === man.sources[0] ? '' : `\n//@file ${n}\n`) + t(n)).join('');
const fs = baseFS({ ...files, ...libs, ...sourcesOf(code) }, inc);
let m = null;
try {
  m = await buildUser({
    files, code, mods: null, taken: [], log: l => log.push(l),
    compile: async job => compile(module, fs, job),
    link: async (plan, objs) => link(module, fs, plan, objs),
  });
} catch (e) {
  console.log('ERR', e.message);
}
const c = complaints(log);
for (const x of c) console.log(`${x.kind}: ${x.file || ''}${x.line ? ':' + x.line : ''}: ${x.text}`);
if (!c.length) console.log(log.join('\n').slice(0, 6000));
if (!m) {
  console.log('BUILD FAILED');
  process.exit(1);
}
mkdirSync('build/tmp', { recursive: true });
writeFileSync('build/tmp/pager_mod.bin', m.data);
console.log(`PAGER: ${m.name} ${m.size} bytes at ${m.at.toString(16)} id ${m.id} ver ${m.ver.toString(16)} api ${m.api}`);
