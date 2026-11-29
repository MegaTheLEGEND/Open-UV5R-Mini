// The site's ready-built apps: builds each version that has app modules (the newest commit, then the releases) with
// every app in, and writes market/index.json and market/<sha>/<id>.bin. Run by mksite.py.
//   node web/tools/mkmarket.mjs SITE
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { build } from './nodebuild.mjs';
import { buildName } from '../lib/versions.js';
import { systemOf, headOf, modulesOf } from '../lib/patch.js';

const site = process.argv[2];
const index = JSON.parse(readFileSync(`${site}/versions/index.json`, 'utf8'));
const versions = [];
for (const sha of [...new Set([index.head, ...index.releases.map(r => r.sha)])]) {
  const v = JSON.parse(readFileSync(`${site}/versions/${sha}.json`, 'utf8'));
  if (!('src/module/map.h' in v.files)) continue;
  // the defaults, with every app
  const on = Object.fromEntries(v.features.filter(f => /^ENABLE_APP_/.test(f.name) && f.name !== 'ENABLE_APP_FMTX').map(f => [f.name, 1]));
  const name = buildName(index, { sha });
  const image = await build(site, sha, on, name);
  const h = headOf(systemOf(image)), c = index.commits.find(x => x.sha === sha);
  mkdirSync(`${site}/market/${sha}`, { recursive: true });
  const apps = modulesOf(image).map(m => {
    writeFileSync(`${site}/market/${sha}/${m.id}.bin`, m.data);
    const { data, ...rest } = m;
    return rest;
  });
  if (!apps.length) throw new Error(sha + ': no apps in the image');
  versions.push({ sha, name: name.replace(/-web$/, ''), date: c?.date || '', layout: h.layout, api: h.api, apps,
    release: index.releases.some(r => r.sha === sha) });
}
// newest first: a release made from the newest commit counts as that release
mkdirSync(`${site}/market`, { recursive: true });
writeFileSync(`${site}/market/index.json`, JSON.stringify({ versions }, null, 1));
console.log(`market: ${versions.map(v => `${v.name} (${v.apps.length} apps)`).join(', ') || 'none'}`);
