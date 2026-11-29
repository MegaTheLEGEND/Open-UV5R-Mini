// The site's ready-built apps (market/, made by web/tools/mkmarket.mjs): index.json lists the versions, newest first,
// and each version's apps; market/<sha>/<id>.bin is an app as it goes into the radio. One set does for both kinds.
import { crc32 } from './patch.js';
import { appById } from './appinfo.js';

export async function loadMarket(base) {
  const r = await fetch(base + 'market/index.json', { cache: 'no-cache' });
  if (!r.ok) throw new Error('this copy of the site has no apps');
  return r.json();
}

export async function fetchApp(base, sha, app) {
  const r = await fetch(`${base}market/${sha}/${app.id}.bin`);
  if (!r.ok) throw new Error(`${app.name}: ${r.status}`);
  const data = new Uint8Array(await r.arrayBuffer());
  if (data.length !== app.size || crc32(data) !== app.crc) throw new Error(app.name + ': damaged download, try again');
  return { ...app, data };
}

// Every app of the market and of the radio (have: lib/updater.js radioInfo, or null without a radio).
// state: 'available' | 'installed' | 'update' | 'old' (needs a newer system) | 'builtin' | 'unknown' (only in the radio)
export function shelf(version, have) {
  const out = [];
  for (const a of version ? version.apps : []) {
    const info = appById(a.id) || { id: a.id, title: a.name, cat: 'Other', text: '', img: null };
    const mod = have?.mods.find(m => m.id === a.id) || null;
    const fits = !have || (a.api >>> 16 === have.api >>> 16 && (a.api & 0xFFFF) <= (have.api & 0xFFFF));
    out.push({ ...info, name: a.name, app: a, mod,
      state: mod && mod.crc === a.crc ? 'installed' : !fits ? 'old' : mod ? 'update' : 'available' });
  }
  for (const m of have?.mods || []) {
    if (out.some(x => x.app.id === m.id)) continue;
    const info = appById(m.id) || { id: m.id, title: m.name, cat: 'Other', text: '', img: null };
    out.push({ ...info, name: m.name, app: { id: m.id, size: m.size, sectors: Math.ceil(m.size / 4096) }, mod: m, state: 'unknown' });
  }
  if (version) out.push({ ...appById(0), app: { id: 0, size: 0 }, mod: null, state: 'builtin' });
  return out;
}
