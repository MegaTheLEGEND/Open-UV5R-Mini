// Builds a version with the site's WebAssembly toolchain in Node, as the page does: for mkmarket.mjs and
// tests/web_build.mjs. site: the folder mksite.py makes; sha: one of its versions/.
import { readFileSync } from 'node:fs';
import { gunzipSync } from 'node:zlib';
import { cpus } from 'node:os';
import { Worker } from 'node:worker_threads';
import { makePlan, SDK_LIBS, BUILTINS } from '../lib/plan.js';
import { baseFS, link } from '../lib/buildcore.js';

let module = null;

export async function build(site, sha, switches, fwBuild, goal = 'all', log = console.log) {
  const rd = p => new Uint8Array(readFileSync(`${site}/${p}`));
  module = module || await WebAssembly.compile(gunzipSync(readFileSync(`${site}/toolchain/llvm.wasm.gz`)));
  const ver = JSON.parse(readFileSync(`${site}/versions/${sha}.json`, 'utf8'));
  const inc = JSON.parse(readFileSync(`${site}/toolchain/clang-include.json`, 'utf8'));
  const files = { ...ver.files, [SDK_LIBS[0]]: rd('sdk/cpu.a'), [SDK_LIBS[1]]: rd('sdk/media.a'),
    [SDK_LIBS[2]]: rd('sdk/btctrler.a'), [BUILTINS]: rd('toolchain/libclang_rt.builtins.a') };
  const plan = makePlan(ver.files, switches, fwBuild, goal);

  // the page's worker pool, with Node's workers running the same buildcore.compile
  const code = `
import { parentPort, workerData } from 'node:worker_threads';
import { baseFS, compile } from '${new URL('../lib/buildcore.js', import.meta.url).href}';
const fs = baseFS(workerData.files, workerData.inc);
parentPort.on('message', job => { const r = compile(workerData.module, fs, job); parentPort.postMessage(r); });`;
  const n = Math.min(cpus().length, 8);
  const workers = Array.from({ length: n }, () => new Worker(new URL('data:text/javascript,' + encodeURIComponent(code)),
    { workerData: { module, files, inc } }));
  const queue = plan.compile.slice(), objs = {};
  let failed = '';
  const t = Date.now();
  await Promise.all(workers.map(async w => {
    while (queue.length && !failed) {
      const job = queue.shift();
      const r = await new Promise(res => { w.once('message', res); w.postMessage(job); });
      for (const l of r.log) log('  ' + l);
      if (r.code) { failed = `${job.src} (exit ${r.code})`; break; }
      objs[job.obj] = r.obj;
    }
  }));
  workers.forEach(w => w.terminate());
  if (failed) throw new Error('compile FAILED: ' + failed);
  const r = link(module, baseFS(files, inc), plan, objs);
  for (const l of r.log) log('  ' + l);
  if (r.code) throw new Error(`link FAILED (exit ${r.code})`);
  log(`${sha.slice(0, 7)} ${goal}: ${plan.compile.length} files, ${r.bin.length} bytes in ${((Date.now() - t) / 1000).toFixed(1)} s`);
  return r.bin;
}
