// The phase-3b PIN example through the page's own app builder. It must build against the real headers and say that PC6
// is a hardware mod; no radio is needed for this check.
//   node tests/pin_example_host.mjs [--site build/site]
// Needs build/site/toolchain, like tests/rf_example_host.mjs: there is no silent skip.
import { existsSync, readFileSync, readdirSync, statSync } from 'node:fs';
import { gunzipSync } from 'node:zlib';
import { baseFS, compile, link } from '../web/lib/buildcore.js';
import { SDK_LIBS, BUILTINS } from '../web/lib/plan.js';
import { buildUser } from '../web/lib/userapp.js';
import { sourcesOf } from '../web/lib/appfiles.js';
import { entry } from '../web/lib/ours.js';

const site = process.argv.includes('--site') ? process.argv[process.argv.indexOf('--site') + 1] : 'build/site';
const wasm = `${site}/toolchain/llvm.wasm.gz`;
if (!existsSync(wasm)) {
  console.log(`FAIL: the page toolchain is not built (${wasm}); build/site is required for the PIN example check`);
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

const code = readFileSync('web/examples/pin.c', 'utf8');
const fs = baseFS({ ...files, ...libs, ...sourcesOf(code) }, inc), log = [];
let made = null;
try {
  made = await buildUser({ files, code, mods: null, taken: [], log: l => log.push(l),
    compile: async job => compile(module, fs, job), link: async (plan, objs) => link(module, fs, plan, objs) });
} catch (e) {
  console.log('FAIL the page could not build web/examples/pin.c: ' + e.message + '\n' + log.join('\n'));
  process.exit(1);
}
check(made.name === 'PIN' && made.size > 0, 'web/examples/pin.c builds through the page');
const e = entry(code, 'pin.c');
check(e.cat === 'Hardware mod' && /PC6/.test(e.warn), 'the card warns that PC6 is a hardware mod');
if (bad) console.log(`FAIL: ${bad} failed`);
else console.log('ok: the PIN example through the page builder');
process.exit(bad ? 1 : 0);
