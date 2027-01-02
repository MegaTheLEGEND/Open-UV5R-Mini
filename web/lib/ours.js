// Our apps that aren't part of a build: github.com/MegaTheLEGEND/UV-5R-Mini-Apps. The site has a copy of them (apps/index.json, by
// mksite.py) and each one built for the external flash (market/, by mkmarket.mjs). What changed in the repository since then is read
// from GitHub and built on the page. Used by apps.js and, in Node, mkmarket.mjs and tests/userapp_host.mjs.
import { nameOf, versionOf, authorOf, warnOf, rfOf, homeOf, word, forShelf } from './userapp.js';
import { aboutOf, applyManifest, fetchRepo } from './repos.js';
import { joinFiles } from './appfiles.js';
import { crc32 } from './patch.js';

export const OURS = { owner: 'MegaTheLEGEND', name: 'UV-5R-Mini-Apps', ref: '', path: '' };
const STORE = 'uv5r-ours', EVERY = 10 * 60e3;
export const CATS = ['Home screens', 'Tools', 'Listen', 'Digital', 'Data', 'Games', 'Bluetooth', 'Other', 'Hardware mod'];
export const HOME = 'Home screens';   // an app that can be the home screen (APP_HOME 1) is listed here, not in its own category
// An app that needs a change to the radio itself (APP_MOD: what change) has a section of its own, and its card says so first, and
// whether it has been tried with the change on a radio (APP_MOD_TRIED: by whom, when). (Hidden until tried before 1.0.11.)
export const HW = 'Hardware mod';
export const RF_WARN = 'RF: it can transmit; the core checks the band, power and every other refusal.';

export const sumOf = code => crc32(new TextEncoder().encode(code));

// one source file -> what its card needs
export function entry(code, path, pictures = []) {
  const name = nameOf(code), pic = path.replace(/^.*\//, '').replace(/\.(c|cpp)$/, '.png'), cat = word(code, 'CATEGORY'), news = word(code, 'NEWS'), hw = word(code, 'MOD', 400), tried = word(code, 'MOD_TRIED', 120), rf = rfOf(code);
  if (!name) throw new Error(path + ': no USER_APP line');
  const ver = versionOf(code);
  return { name, ver, author: authorOf(code), path, code, sum: sumOf(code), title: word(code, 'TITLE') || name, cat: hw ? HW : homeOf(code) ? HOME : CATS.includes(cat) && cat !== HW && cat !== HOME ? cat : 'Other', text: aboutOf(code, name).replace(/^./, c => c.toUpperCase()), rf: !!rf,
    classic: /^[ \t]*#[ \t]*define[ \t]+APP_CLASSIC[ \t]+1\b/m.test(code), fmtx: /^[ \t]*#[ \t]*define[ \t]+APP_FM_TX[ \t]+1\b/m.test(code),
    warn: [hw && 'Hardware mod: it needs ' + hw.replace(/[.]$/, '') + '.' + (tried ? '' : ' Not yet tried with the change on a radio.'), rf && RF_WARN, warnOf(code)].filter(Boolean).join(' '), hidden: false, news: news ? { [`${ver >> 8}.${ver & 255}`]: news } : {}, pic: pictures.includes(pic) ? 'apps/pictures/' + pic : null };
}

// of the site's copy: its code, with its manifest (mksite.py: code, or files: [{name, text}])
export const codeOf = a => applyManifest(a.files ? joinFiles(a.files) : a.code, a.manifest);

// the site's copy
export async function loadOurs(base, get = u => fetch(u, { cache: 'no-cache' })) {
  const r = await get(base + 'apps/index.json');
  if (!r.ok) throw new Error('our apps: ' + r.status);
  const d = await r.json();
  return { sha: d.sha, time: d.time || 0, pictures: d.pictures, apps: d.apps.map(a => entry(codeOf(a), a.path, d.pictures)) };
}

// What the repository has now, looked at once in ten minutes; null: nothing newer, or GitHub can't be asked
export async function newerOurs(site, now = Date.now(), get = (u, o) => fetch(u, o)) {
  const open = kept => kept.sha === site.sha || !kept.apps ? null : { sha: kept.sha, pictures: site.pictures, apps: kept.apps.map(a => entry(a.code, a.path, site.pictures)) };
  let kept = null;
  try { kept = JSON.parse(localStorage.getItem(STORE) || 'null'); } catch { /* private window */ }
  if (kept && kept.at > now - EVERY && kept.from === site.sha) return open(kept);
  try {
    const r = await fetchRepo(OURS, get, kept?.apps ? [site.sha, kept.sha] : [site.sha], Infinity);   // our own repository has no limit
    const older = !r.same && r.time < (site.time || 0);      // GitHub answers with an older commit for a while after a push
    kept = { at: now, from: site.sha, sha: r.sha, apps: older ? null : r.same ? (r.sha === site.sha ? null : kept.apps) : r.apps.map(a => ({ path: a.path, code: a.code })) };
    try { localStorage.setItem(STORE, JSON.stringify(kept)); } catch { /* full, or a private window */ }
    return open(kept);
  } catch { return null; }
}

// the version of the market to take one from: the newest whose apps the radio's system runs. The market has only the
// newest ones; a radio on an older version (have.sha, its commit) gets one with nothing ready-built: compiled here
export const shelfVersion = (market, have) => market?.versions.find(v => v.extra && (!have || (v.api >>> 16 === have.api >>> 16 && (v.api & 0xFFFF) <= (have.api & 0xFFFF))))
  || liveVersion(have);
const liveVersion = have => have?.sha ? { sha: have.sha, api: have.api, extra: [], live: true } : null;
export const builtOf = (version, app) => version?.extra?.find(x => x.name === app.name && x.sum === app.sum) || null;

// The site's built one, for this radio; null: there is none of this source
export async function fetchOurs(base, version, app, have, get = u => fetch(u)) {
  const x = builtOf(version, app);
  if (!x) return null;
  const r = await get(`${base}market/${version.sha}/${x.file}`);
  if (!r.ok) throw new Error(`${app.name}: ${r.status}`);
  const bin = new Uint8Array(await r.arrayBuffer());
  if (bin.length !== x.size || crc32(bin) !== x.crc) throw new Error(app.name + ': damaged download, try again');
  return forShelf(bin, have, app.name, app.code);
}

// Their rows for the list. have: lib/updater.js radioInfo, or null. state as in market.js; 'old': this radio's system can't have it yet
// 'classic': the app needs classic Bluetooth (APP_CLASSIC), and the radio does not say that its system has it (@sys caps, BT_CAP_CLASSIC)
export function ourRows(apps, market, have) {
  const v = shelfVersion(market, have);
  return apps.map(a => {
    const mod = have?.all.find(m => m.name === a.name && m.ext) || have?.all.find(m => m.name === a.name) || null, built = builtOf(v, a);
    const missing = !built && !v?.live && v?.extra?.every(x => x.name !== a.name) && !a.fresh;     // this version can't have it (APP_NEEDS)
    const can = !!v && !missing && (!have || !!have.shelf), move = can && !!mod && !mod.ext;
    const no = !!have && a.classic && !(have.caps & 0x20);
    return { ...a, id: 'o:' + a.name, ours: true, noFmtx: !!have && a.fmtx && !(have.caps & 0x100),   // it runs, but cannot transmit on FM
      img: null, mod, move, app: { id: mod?.id || 0, ver: a.ver, size: built?.size || mod?.size || 0, crc: a.sum },
      state: !have ? 'available' : no && can ? (mod ? 'installed' : 'classic') : mod ? (can && (move || mod.ver < a.ver) ? 'update' : 'installed') : can ? 'available' : 'old' };
  });
}

// One of ours that other people's repositories have too, by name: one card, with a choice of whose to install.
// others: [{key, label, app}] (lib/repos.js apps); pick: the chosen key, '' ours; from: whose was last sent to the radio.
export function withSource(x, others, pick, from) {
  if (!others.length) return x;
  const s = others.find(o => o.key === pick), key = s ? s.key : '';
  const out = { ...x, source: key, sources: [{ key: '', label: 'Open UV-5R Mini' }, ...others.map(o => ({ key: o.key, label: o.label }))],
    swap: !!x.mod && key !== (from || '') };
  if (!s) return out;
  const a = s.app;
  return { ...out, theirs: true, label: s.label, code: a.code, author: a.author, text: a.about, warn: s.warn || '',
    app: { ...x.app, ver: a.ver, size: x.mod?.size || 0, crc: a.sum },
    state: !x.mod || x.state === 'old' ? x.state : x.mod.ver < a.ver || x.move ? 'update' : 'installed' };
}
