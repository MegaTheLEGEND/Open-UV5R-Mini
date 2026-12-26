// The site's ready-built apps: builds the newest commit and the newest release with every app in (a radio on any other
// version has its apps compiled in the browser, web/lib/ours.js liveVersion), and writes market/index.json and market/<sha>/<id>.bin. Then our apps that aren't part of a build (SITE/apps, from
// the UV-5R-Mini-Apps repository) for the external flash, market/<sha>/x-<name>.bin, for each version that has one. Run by mksite.py.
//   node web/tools/mkmarket.mjs SITE
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { existsSync } from 'node:fs';
import { build, buildApp } from './nodebuild.mjs';
import { codeOf, entry } from '../lib/ours.js';
import { buildName } from '../lib/versions.js';
import { cfgCode } from '../lib/cfg.js';
import { systemOf, headOf, modulesOf } from '../lib/patch.js';

const site = process.argv[2];
const index = JSON.parse(readFileSync(`${site}/versions/index.json`, 'utf8'));
const versions = [], ours = existsSync(`${site}/apps/index.json`) ? JSON.parse(readFileSync(`${site}/apps/index.json`, 'utf8')).apps.map(a => entry(codeOf(a), a.path)) : [];
for (const sha of new Set([index.head, ...index.releases.slice(0, 1).map(r => r.sha)])) {
  const v = JSON.parse(readFileSync(`${site}/versions/${sha}.json`, 'utf8'));
  if (!('src/module/map.h' in v.files)) continue;
  // the defaults, with every app
  const on = Object.fromEntries(v.features.filter(f => /^ENABLE_APP_/.test(f.name) && f.name !== 'ENABLE_APP_FMTX').map(f => [f.name, 1]));
  const name = buildName(index, { sha }, cfgCode(v.features, on));
  const image = await build(site, sha, on, name);
  const h = headOf(systemOf(image)), c = index.commits.find(x => x.sha === sha);
  mkdirSync(`${site}/market/${sha}`, { recursive: true });
  const apps = modulesOf(image).map(m => {
    writeFileSync(`${site}/market/${sha}/${m.id}.bin`, m.data);
    const { data, ...rest } = m;
    return rest;
  });
  if (!apps.length) throw new Error(sha + ': no apps in the image');
  let extra;
  if (/\bMAP_RUN\b/.test(v.files['src/module/map.h'])) {
    extra = [];
    for (const a of ours) {
      const m = await buildApp(site, v.files, a.code);
      if (!m) { console.log(`  ${name}: not ${a.name}, which needs a newer system`); continue; }
      const file = `x-${a.path.replace(/^.*\//, '').replace(/\.c$/, '')}.bin`;
      writeFileSync(`${site}/market/${sha}/${file}`, m.data);
      extra.push({ name: a.name, sum: a.sum, size: m.size, crc: m.crc, api: m.api, file });
    }
  }
  versions.push({ sha, name: name.replace(/-web(-[0-9a-f]{6,16})?(-c[0-9a-f]+)?$/, ''), date: c?.date || '', layout: h.layout, api: h.api, apps, extra,
    release: index.releases.some(r => r.sha === sha) });
}
// newest first: a release made from the newest commit counts as that release
mkdirSync(`${site}/market`, { recursive: true });
writeFileSync(`${site}/market/index.json`, JSON.stringify({ versions }, null, 1));
console.log(`market: ${versions.map(v => `${v.name} (${v.apps.length} apps${v.extra ? ` and ${v.extra.length}` : ''})`).join(', ') || 'none'}`);
