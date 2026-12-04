// The page's own builder, only the RF example: the built header's "RF\0" at offset 44, and the card's RF flag.
//   node tests/rf_example_host.mjs [--site build/site]
// Needs the built site's WebAssembly toolchain, like tests/userapp_host.mjs. Without it, this test fails: it never
// skips the marker assertion, so a clean checkout cannot pass make check with an unbuilt page toolchain.
import { existsSync, readFileSync, readdirSync, statSync } from 'node:fs';
import { gunzipSync } from 'node:zlib';
import { baseFS, compile, link } from '../web/lib/buildcore.js';
import { SDK_LIBS, BUILTINS } from '../web/lib/plan.js';
import { buildUser, rfOf } from '../web/lib/userapp.js';
import { sourcesOf } from '../web/lib/appfiles.js';
import { entry } from '../web/lib/ours.js';

const site = process.argv.includes('--site') ? process.argv[process.argv.indexOf('--site') + 1] : 'build/site';
const wasm = `${site}/toolchain/llvm.wasm.gz`;
if (!existsSync(wasm)) {
  console.log(`FAIL: the page toolchain is not built (${wasm}); build/site is required for the RF marker check`);
  process.exit(1);
}
let bad = 0;
const check = (ok, what) => { bad += !ok; console.log((ok ? 'ok    ' : 'FAIL  ') + what); };

const module = await WebAssembly.compile(gunzipSync(readFileSync(wasm)));
const inc = JSON.parse(readFileSync(`${site}/toolchain/clang-include.json`, 'utf8'));
const files = {};
const walk = d => {
  for (const n of readdirSync(d)) {
    const p = `${d}/${n}`;
    if (statSync(p).isDirectory()) walk(p);
    else if (/\.(c|h|S|s|ld|inc|mk)$/.test(n)) files[p] = readFileSync(p, 'utf8').replace(/\r/g, '');
  }
};
walk('src');
for (const n of readdirSync('.')) if (n === 'Makefile' || n.endsWith('.mk')) files[n] = readFileSync(n, 'utf8').replace(/\r/g, '');
const libs = { [SDK_LIBS[0]]: 1, [SDK_LIBS[1]]: 1, [SDK_LIBS[2]]: 1, [BUILTINS]: new Uint8Array(readFileSync(`${site}/toolchain/libclang_rt.builtins.a`)) };
for (const k of SDK_LIBS) libs[k] = new Uint8Array(0);

const code = readFileSync('web/examples/rf.c', 'utf8');
const fs = baseFS({ ...files, ...libs, ...sourcesOf(code) }, inc), log = [];
let made = null;
try {
  made = await buildUser({ files, code, mods: null, taken: [], log: l => log.push(l),
    compile: async job => compile(module, fs, job), link: async (plan, objs) => link(module, fs, plan, objs) });
} catch (e) {
  console.log('FAIL the page could not build web/examples/rf.c: ' + e.message + '\n' + log.join('\n'));
  process.exit(1);
}
check(made.data[44] === 0x52 && made.data[45] === 0x46 && made.data[46] === 0,
  '"RF\\0" is at the header modes offset (44)');
check(rfOf(code) && made.name === 'RF', 'the page saw APP_RF and named the image RF');
const e = entry(code, 'rf.c');
check(e.rf && /RF/.test(e.warn), 'the card gets the RF flag: ' + e.warn);
if (bad) console.log(`FAIL: ${bad} failed`);
else console.log('ok: the RF example through the page builder');
process.exit(bad ? 1 : 0);
