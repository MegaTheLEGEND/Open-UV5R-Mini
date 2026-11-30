// Builds one C file of web/extra as the Apps page does, with the site's WebAssembly toolchain (build/site) and this checkout's sources.
import { readFileSync, readdirSync, statSync } from 'node:fs';
import { gunzipSync } from 'node:zlib';
import { baseFS, compile, link } from '../web/lib/buildcore.js';
import { SDK_LIBS, BUILTINS } from '../web/lib/plan.js';
import { buildUser, SRC } from '../web/lib/userapp.js';

export async function buildExtra(name, mods, site = 'build/site') {
  const module = await WebAssembly.compile(gunzipSync(readFileSync(`${site}/toolchain/llvm.wasm.gz`)));
  const inc = JSON.parse(readFileSync(`${site}/toolchain/clang-include.json`, 'utf8')), files = {}, libs = {};
  const walk = d => { for (const n of readdirSync(d)) { const p = `${d}/${n}`; if (statSync(p).isDirectory()) walk(p); else if (/\.(c|h|S|s|ld|inc|mk)$/.test(n)) files[p] = readFileSync(p, 'utf8').replace(/\r/g, ''); } };
  walk('src');
  for (const n of readdirSync('.')) if (n === 'Makefile' || n.endsWith('.mk')) files[n] = readFileSync(n, 'utf8').replace(/\r/g, '');
  for (const k of SDK_LIBS) libs[k] = new Uint8Array(0);
  libs[BUILTINS] = new Uint8Array(readFileSync(`${site}/toolchain/libclang_rt.builtins.a`));
  const code = readFileSync(`web/extra/${name}.c`, 'utf8').replace(/\r/g, ''), fs = baseFS({ ...files, ...libs, [SRC]: code }, inc), log = [];
  return buildUser({ files, code, mods, log: l => log.push(l), compile: async job => compile(module, fs, job), link: async (plan, objs) => link(module, fs, plan, objs) })
    .catch(e => { throw new Error(e.message + ' ' + log.join(' | ')); });
}
