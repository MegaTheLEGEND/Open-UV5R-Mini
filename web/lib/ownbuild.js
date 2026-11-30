// Builds people's own apps on the page (userapp.js with the site's compiler): for make.js and sources.js.
import { loadToolchain, startWorker } from './build.js';
import { loadIndex, loadVersion } from './versions.js';
import { buildUser, hasNeeds, SRC, HEADER } from './userapp.js';
import { APPS } from './appinfo.js';

const BASE = new URL('..', import.meta.url).href;

async function sources(sha) {
  const index = await loadIndex(BASE);
  const v = await loadVersion(BASE, index, sha || index.head);
  if (!('src/module/map.h' in v.files)) throw new Error('this site has no version to build apps against');
  const files = { ...v.files };
  if (!files[HEADER]) {                            // a version from before there was one: the newest one's does for it
    const n = await loadVersion(BASE, index, index.head);
    if (!n.files[HEADER]) throw new Error('this site can\'t build apps yet');
    files[HEADER] = n.files[HEADER];
  }
  return files;
}

// does a version have what an app asks for (APP_NEEDS)?
export const versionHas = async (sha, code) => hasNeeds(await sources(sha), code);

// code: one app's source; sha: the version to build against; mods: the radio's apps (null: no radio). -> the module
export async function buildOwn(code, sha, mods, log, out = () => {}) {
  const files = await sources(sha), tc = await loadToolchain(BASE, log);
  const w = startWorker(tc, { ...files, [SRC]: code });
  try {
    await w.ready;
    return await buildUser({ files, code, mods, taken: APPS.map(a => a.name), log: l => { out(l); log(l); },
      compile: job => w.call('compile', { job }), link: (plan, objs) => w.call('link', { plan, objs }) });
  } finally { w.stop(); }
}

// several, one after the other: each gets a place the ones before it leave free
export async function buildAll(codes, sha, mods, log) {
  const made = [];
  let now = mods.slice();
  for (const c of codes) {
    const m = await buildOwn(c, sha, now, log);
    now = [...now.filter(x => x.id !== m.id), { at: m.at, id: m.id, size: m.size, crc: m.crc, name: m.name, ver: m.ver }];
    made.push(m);
  }
  return made;
}
