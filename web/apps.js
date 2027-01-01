// The Apps tab of remote.html: every app there is, with or without a radio; what is in the connected radio, what has an
// update, adding and removing, and the system's own update. remote.js owns the link and calls connected() and
// disconnected(). See docs/PATCH-UPDATE.md.
import { hasPage, openOnRadio } from './webapps.js';
import { buildFirmware } from './lib/build.js';
import { loadIndex, loadVersion, buildName } from './lib/versions.js';
import { prefetchToolchain } from './lib/build.js';
import { cfgCode, cfgSwitches } from './lib/cfg.js';
import { remember, recall } from './lib/buildcache.js';
import { loadMarket, fetchApp, shelf } from './lib/market.js';
import { ZH_PACK, loadZhPack } from './lib/zhpack.js';
import { roomOf, verText, systemOf, sectorSum, headOf, modulesOf } from './lib/patch.js';
import { loadOurs, newerOurs, ourRows, withSource, entry, fetchOurs, shelfVersion, CATS } from './lib/ours.js';
import { buildOwn, withApp } from './lib/ownbuild.js';
import { systemNews, appNews } from './lib/news.js';
import { APP_ROOM, RUN_KB, appPicture, appText, appAuthor } from './lib/appinfo.js';
import { KINDS } from './lib/ufw.js';
import { working } from './lib/working.js';
import { stayOn } from './lib/awake.js';
import { countInstall, countApps, voteOf, castVote } from './lib/installs.js';
import { loadCounts, countOf, issuesUrl, votesOf, installsOf } from './lib/issues.js';
import { idOf, modeOf, modesOf } from './lib/userapp.js';
import { isApp, renderSwitches } from './lib/switches.js';
import { canRun, runOnce, GOOD_LAYOUT, radioInfo, askRadio, waitMenu, radioState, inSlot, bye, compare, holdBack, install, commitOf, scanArea, clearArea } from './lib/updater.js';
import { t } from './lib/i18n.js';

const $ = id => document.getElementById(id);
const BASE = new URL('.', import.meta.url).href;
const DAY = 24 * 3600 * 1000;
let link = null, have = null, index = null, market = null, version = null, busy = false, own = null, ours = [];
let counts = {};                         // the apps' issues (lib/issues.js)
let after = () => {};                    // what to do when the radio restarts (remote.js)
let show = 'all', search = '', cat = '', fresh = false, opened = null;   // the view, search, category ('' all), only not installed, the sheet's app
const SHOW_MODS = new URLSearchParams(location.search).has('mods');   // apps needing a hardware change, not tried with it yet (ours.js HW)
const picked = new Map();                // app id -> 'add' | 'remove': changes waiting to be sent in one go
// An app of ours that an added repository has too: whose is chosen, and whose went to the radio last
const kept = k => { try { return JSON.parse(localStorage.getItem(k) || '{}') || {}; } catch { return {}; } };
const keep = (k, name, v) => { try { localStorage.setItem(k, JSON.stringify({ ...kept(k), [name]: v })); } catch { /* */ } };
let others = () => [];                   // name -> what the added repositories have of it (sources.js)
export const setOthers = fn => { others = fn; };
export const chosenSource = name => kept('uv5r-source')[name] || '';
export const chooseSource = (name, key) => keep('uv5r-source', name, key);
let added = () => [];                    // the added repositories' apps that are none of ours (sources.js)
export const setRepoApps = fn => { added = fn; };

// An added repository's app as a row like ours. all: who has that name, the chosen one first
function repoRow({ name, all }) {
  const s = all.find(o => o.key === chosenSource(name)) || all[0];
  let e;
  try { e = entry(s.app.code, s.app.path); } catch { return null; }
  const [x] = ourRows([{ ...e, fresh: true, news: {} }], market, have), from = kept('uv5r-from')[name];
  return { ...x, theirs: true, repo: true, from: s.owner, label: s.owner, source: s.key,
    sources: all.length > 1 ? all.map(o => ({ key: o.key, label: o.label })) : undefined, swap: all.length > 1 && !!x.mod && !!from && from !== s.key };
}
export const updating = () => busy;
document.addEventListener('repos-changed', () => render());
export const radioApps = () => have?.all || null;
export const radioHave = () => have;
// every app the page knows that offers modes for MODULATION (the CPS, lib/modes.js): ours, then the added repositories'
let modeList = null, modeFrom = '';
export const modeApps = () => { const last = kept('uv5r-mode-ids'); return appModes().map(k => ({ ...k, last: last[k.app] || 0 })); };
function appModes() {
  const all = [...ours, ...added().map(a => (a.all.find(o => o.key === chosenSource(a.name)) || a.all[0]).app)];
  const from = all.map(a => a.name + (a.sum || a.code.length)).join();
  if (modeList && from === modeFrom) return modeList;
  modeFrom = from; modeList = [];
  for (const a of all) try {
    if (modeOf(a.code) && !modeList.some(m => m.app === a.name)) modeList.push({ app: a.name, modes: modesOf(a.code) || [a.name.slice(0, 12)], own: idOf(a.code) });
  } catch { /* its APP_MODES is wrong: it would not build either */ }
  return modeList;
}
export const ourNames = () => ours.map(a => a.name);
export const marketVersion = () => {       // the newest of the site's that the connected radio can run apps of
  const fits = v => !have || (v.api >>> 16 === have.api >>> 16 && (v.api & 0xFFFF) <= (have.api & 0xFFFF));
  return market?.versions.find(fits)?.sha || have?.sha || null;
};
// An app needs a newer system: the newest of the site's is chosen at the top, if this radio can go to it. -> its name, or ''
// fits: async sha -> has that version what the app needs?
export async function chooseNewer(fits) {
  const v = market?.versions[0];
  if (busy || own || !v || !have || !(await fits(v.sha))) return '';
  const was = [version, $('a-sysver').value];
  const set = (ver, sys) => { version = ver; $('a-version').value = ver?.sha || ''; $('a-sysver').value = sys; render(); };
  set(v, v.sha);
  if (!pending().system) { set(...was); return ''; }     // it has that one, or the site doesn't know the radio's
  msg(t`Version ${v.name} is chosen: "Update all" puts it in.`);
  show = 'all'; render();
  $('a-all').scrollIntoView({ block: 'center' });
  return v.release ? v.name : t`${v.name}, which is not released yet`;
}
export const hasApp = id => !!have?.all.some(m => m.id === id);   // in the connected radio

function el(tag, cls, text) { const e = document.createElement(tag); if (cls) e.className = cls; if (text != null) e.textContent = text; return e; }
function cardText(cls, text) { const p = el('p', cls); p.append(...appText(text)); return p; }
function msg(text, kind = '') {
  for (const id of ['amsg', 'upmsg', 'fwmsg']) { $(id).textContent = text; $(id).className = 'msg ' + kind; }
  working.say(text, kind);
}
function log(text) { const l = $('alog'); l.textContent += text + '\n'; l.scrollTop = l.scrollHeight; working.line(text); }
$('alog').setAttribute('translate', 'no');
$('a-cards').setAttribute('translate', 'no');
$('a-sheet-body').setAttribute('translate', 'no');
function bar(a, b) { $('abar').hidden = false; $('abar').max = b; $('abar').value = a; working.progress(a, b); }
const kb = n => (n / 1024).toFixed(1) + ' KB';
const split = v => 'src/module/map.h' in v.files;
// the radio's build and the site's newest, as commits of the site's index
const here = () => (index && have && commitOf(index, have.build)) || null;
const firmwareOf = () => { const c = here(); return have ? index.releases.find(r => r.sha === c?.sha)?.tag || have.build : ''; };
const commit = sha => index?.commits.find(c => c.sha === sha) || null;
// The Chinese font pack (lib/zhpack.js): an app of the external flash the menu hides, so it has a row of its own here
// when a radio is connected; it is installed and deleted as any other app (getApps, applyNow, actions)
function zhRow() {
  if (!have) return null;
  const mod = have.ext.find(m => m.id === ZH_PACK.id && m.name === ZH_PACK.name) || null;
  return { id: 'zh-font', zh: true, ours: true, name: ZH_PACK.name, title: t('Chinese language pack'), cat: 'Other',
    text: t('Chinese on the radio\'s screen: menus, messages and channel names, in 12-pixel characters. It is kept in the external flash, not in the system image, so the system stays small. The radio needs a build made with Simplified Chinese (Screen language); without this pack that build shows English.'),
    pic: null, author: null, app: { id: ZH_PACK.id, size: ZH_PACK.size, ver: ZH_PACK.ver }, mod, state: mod ? 'installed' : 'available' };
}
function apps() {
  const h = here(), v = version && commit(version.sha);
  const std = shelf(version, have, !!(h && v && h.time >= v.time));
  const zh = zhRow();
  if (zh) std.push(zh);
  // some of ours are a part of older versions: those count while the radio has no room for apps in the external flash
  const here_ = have ? !!have.shelf : !!shelfVersion(market, null), mine = ourRows(ours, market, have).filter(o => !o.hidden || o.mod || SHOW_MODS)
    .map(o => withSource(o, others(o.name), chosenSource(o.name), kept('uv5r-from')[o.name]));
  const taken = new Set([...mine, ...std.filter(x => x.state !== 'unknown')].map(x => x.name));
  mine.push(...added().filter(a => !taken.has(a.name)).map(repoRow).filter(Boolean));
  return here_ ? [...std.filter(x => !mine.some(o => o.name === x.name)), ...mine]
    : [...std.filter(x => !(x.state === 'unknown' && mine.some(o => o.name === x.name))), ...mine.filter(o => !std.some(x => x.name === o.name && x.state !== 'unknown'))];
}
// the chosen ones as they go to the radio, in order; gone: what is deleted first
async function getApps(list, gone = [], once = false) {
  let now = { ...have, mods: have.mods.filter(m => !gone.includes(m)), ext: have.ext.filter(m => !gone.includes(m)), all: have.all.filter(m => !gone.includes(m)) };
  if (now.shelf) now.shelf = { ...now.shelf, free: now.shelf.of - now.ext.reduce((a, m) => a + m.sectors, 0) };
  if (once) now.shelf = { ...now.shelf, free: now.shelf.of, max: 255 };   // it needs no room there
  const out = [];
  for (const x of list) {
    if (x.zh) { out.push(await loadZhPack(BASE)); continue; }
    if (!x.ours) { out.push(x.app.id === 0 && await fmTx() ? modulesOf(await buildSystem(version.sha)).find(m => m.id === 0) : await fetchApp(BASE, version.sha, x.app)); continue; }
    const v = shelfVersion(market, have);
    let m = x.theirs ? null : await fetchOurs(BASE, v, x, now);   // someone else's is always built here
    if (!m) {
      msg(t`Building ${x.name} ${v.live ? t('for your radio\'s version') : t('which is newer than this page')}. The first time downloads the compiler (21 MB).`);
      m = await buildOwn(x.code, v.sha, now, log, () => {}, []);
    }
    now = withApp(now, m);
    out.push(m);
  }
  return out;
}
// FM RADIO of a system built with FM transmit: the site's copy has none (issue 259), so it is built here
async function fmTx() { return !own && !!+((await radioSwitches(await loadVersion(BASE, index, version.sha, log))).sw.ENABLE_APP_FMTX || 0); }
const sentKey = x => `${x.app.id}:${x.app.crc}`;
const sentBefore = () => { try { return JSON.parse(localStorage.getItem('uv5r-sent') || '[]'); } catch { return []; } };
let held = new Set();                    // app ids that wait for the restart (holdBack): not sent yet
function remember1(list) { for (const x of list) if (x.sources && !x.zh && !held.has(x.app.id)) keep('uv5r-from', x.name, x.source); try { localStorage.setItem('uv5r-sent', JSON.stringify([...new Set([...sentBefore(), ...list.filter(x => !x.zh && !held.has(x.app.id)).map(sentKey)])].slice(-100))); } catch { /* */ } }
// what there is to update: a newer system, apps (market ones). Apps that need the newer system count when it comes along.
function pending() {
  const sha = $('a-sysver').value, h = here(), then = commit(sha);
  const system = !own && !!(h && then && h.sha !== then.sha && h.time < then.time && !(h.fw && h.fw === then.fw) && market?.versions.some(v => v.sha === sha && split2(v) && v.layout === have?.layout));
  const ups = apps().filter(x => x.state === 'update' || (system && version?.sha === sha && x.state === 'old' && x.mod && !x.ours));
  return { system, ups, sha, h, then, name: market?.versions.find(v => v.sha === (system ? sha : version?.sha))?.name || '' };
}
const split2 = v => v.apps.length > 0;
const newsLines = x => {
  if (x.theirs || x.zh) return [];       // our notes are not about their code; the font pack has none of its own
  const n = appNews(x, x.mod?.ver || 0, x.app.ver || 0x100);
  return n.length || !x.move ? n : [t('goes to the external flash')];
};
function newsOf(p) {
  const n = p.system && p.h && p.then ? systemNews(p.h.time, p.then.time) : [];
  for (const x of p.ups) for (const t of newsLines(x)) n.push(`${x.name}: ${t}`);
  const quiet = p.ups.filter(x => !newsLines(x).length);
  if (quiet.length) n.push(t`${quiet.length === p.ups.length ? t('Apps:') : t('Also:')} ${quiet.map(x => x.title).join(', ')}`);
  if (p.system && !n.length) n.push(t('Fixes and small changes'));
  return n;
}
function showNews(n) {
  $('a-news').setAttribute('translate', 'no');
  $('a-news').textContent = '';
  $('a-news').append(...n.map(line => el('li', null, line)));
  $('a-newsbox').hidden = !n.length;
}
const kindOf = () => Object.keys(KINDS).find(k => KINDS[k].kind === have?.kind);

// --- the shelf
const BADGE = { installed: t('Installed'), update: t('Update'), available: '', old: t('Needs newer system'), classic: t('Needs classic Bluetooth'), builtin: t('Part of the system'), unknown: t('Installed') };

function wanted(x) {
  const t = search.trim().toLowerCase();
  if (t && !`${x.title} ${x.name} ${x.cat} ${x.text}`.toLowerCase().includes(t)) return false;
  if (show === 'all') return (!cat || (cat.startsWith('by:') ? x.from === cat.slice(3) : x.cat === cat)) && (!fresh || (!x.mod && x.state !== 'builtin'));
  return (show === 'in' && x.mod) || (show === 'up' && canUpdate(x));
}
const canUpdate = x => x.state === 'update' || (x.state === 'old' && x.mod && !x.ours);
// the one line under an app's name in the list: the first sentence of what it says, without a leading "Experimental"
const summary = x => (x.text.replace(/^Experimental[^.:]*[.:]\s*/i, '').split(/(?<=[.!?])\s|[:;]\s/)[0] || '').replace(/[.:;]$/, '');

// a link to one app: remote.html#apps/simple-home. The address follows the open sheet, and an address with a name opens it
const slug = name => name.toLowerCase().replace(/[^a-z0-9]+/g, '-').replace(/^-|-$/g, '');
const linkedApp = () => { const [tab, name] = location.hash.slice(1).split('/'); return tab === 'apps' && name ? name.toLowerCase() : null; };
let linked = linkedApp();                // asked for by the address, and not shown yet (the list may still be loading)
const address = hash => history.replaceState(history.state, '', hash);

// an app in the list: one row. A tap on it opens the sheet with everything (card)
function row(x) {
  const r = el('div', 'app-row' + (picked.has(x.id) ? ' picked' : '')), b = el('button', 'app-line'), sp = el('span', 'app-lines');
  const tags = el('span', 'app-tags'), now = verText(x.mod?.ver || x.app.ver);
  if (now) tags.append(el('span', null, 'v' + now));
  if (x.warn) tags.append(el('i', 'w', t('warning')));
  if (x.exp) tags.append(el('i', null, t('experimental')));
  if (x.bt) tags.append(el('i', null, t('BT')));
  if (hasPage(x.name)) tags.append(el('i', null, t('web page')));
  if (x.state === 'old') tags.append(el('i', 'w', t('needs newer system')));
  if (x.state === 'classic') tags.append(el('i', 'w', t('needs classic Bluetooth')));
  if (x.state === 'builtin') tags.append(el('i', null, t('built in')));
  if (x.theirs) tags.append(el('i', null, t`from ${x.label}`));
  if (tracked(x)) tags.append(issuesSign(x));
  sp.append(el('span', 'app-name', x.title), el('span', 'app-sum', summary(x)), tags);
  b.type = 'button';
  b.append(appPicture(x), sp);
  // its own entry in the history, so Back (a phone's, the Android app's) closes the drawer
  b.onclick = () => { opened = x.id; history.pushState({ drawer: true }, '', '#apps/' + slug(x.name)); render(); $('a-sheet').showModal(); };
  r.append(b);
  const main = actions(x).find(a => a.main);
  if (main) r.append(main.button);
  return r;
}

// the buttons an app has, the first that matters marked main (the one its row shows)
function actions(x) {
  const out = [];
  const btn = (text, what) => {
    const on = picked.get(x.id) === what, e = el('button', on ? '' : what === 'add' && text !== t('Reinstall') ? 'primary' : '', on ? t('Undo') : text);
    e.type = 'button'; e.disabled = busy || !have;
    if (!have) e.title = t('Connect a radio first');
    const size = !on && what === 'add' && x.app.size ? kb(x.app.size) : '';
    if (size) e.append(el('small', null, size));
    e.setAttribute('aria-label', t`${on ? t('Undo') + ': ' : ''}${text} ${x.title}${size ? ', ' + size : ''}`);
    e.onclick = () => {
      if (!on && x.repo && what === 'add' && !confirm(t`${x.title} is from ${x.from}, not checked by us. An app can hang the radio, change its memory or transmit. ${text} it?`)) return;
      on ? picked.delete(x.id) : picked.set(x.id, what); $('a-sheet').close(); render();
    };
    out.push({ button: e, main: on || what === 'add' && text !== 'Reinstall' });
  };
  if (x.zh) { btn(x.mod ? t('Delete') : t('Install'), x.mod ? 'remove' : 'add'); return out; }   // the font pack: no Open
  if (x.state === 'available') btn(t('Install'), 'add');
  if (x.state === 'old' && !x.mod && !x.ours && canSystem()) btn(t('Install'), 'add');
  if (x.state === 'available' && canRun(have)) {   // without installing it
    const e = el('button', '', t('Run once'));
    e.type = 'button'; e.disabled = busy; e.title = t('Without installing. Gone when other apps need its place or the radio is switched off.');
    e.setAttribute('aria-label', t`Run ${x.title} once, without installing`);
    e.onclick = () => {
      if (x.repo && !confirm(t`${x.title} is from ${x.from}, not checked by us. An app can hang the radio, change its memory or transmit. Run it?`)) return;
      $('a-sheet').close(); runNow(x);
    };
    out.push({ button: e, main: false });
  }
  if (x.state === 'update') btn(x.moves || (x.move && x.mod.ver >= x.app.ver) ? t('Move') : t('Update'), 'add');
  if (x.mod && have) {                     // start it on the radio; with a page of its own, that opens here too
    const e = el('button', '', t('Open'));
    e.type = 'button'; e.disabled = busy;
    e.setAttribute('aria-label', t`Open ${x.title}`);
    e.onclick = async () => { $('a-sheet').close(); if (!await openOnRadio(x.name)) msg(t('The radio did not open it. A system from before this page cannot: update it.'), 'bad'); };
    out.push({ button: e, main: !out.some(a => a.main) });
  }
  if (x.swap && x.state !== 'update') btn(t('Switch source'), 'add');
  if (x.mod) btn(t('Delete'), 'remove');
  if (x.other) btn(t('Reinstall'), 'add');
  return out;
}

function sourceChoice(x) {
  const l = el('label', 'app-source', t('Source ')), s = el('select');
  for (const o of x.sources) { const e = el('option', null, o.label); e.value = o.key; s.append(e); }
  s.value = x.source; s.disabled = busy;
  s.onchange = () => {
    if (s.value && !confirm(t`An app from someone else can hang the radio, change its memory or transmit. Use the code from ${s.selectedOptions[0].text}?`)) { s.value = x.source; return; }
    chooseSource(x.name, s.value);
    picked.delete(x.id);
    render();
    document.dispatchEvent(new Event('source-chosen'));
  };
  l.append(s);
  return l;
}

// ours only: someone else's app has its own repository's issues
const tracked = x => !x.repo && !x.theirs && !x.zh && x.state !== 'unknown';
// drawn here, 16 units wide: GitHub's sign for an open issue, a circle with a dot; a thumb up, turned over for down
const ISSUE = '<circle cx="8" cy="8" r="6.5" fill="none" stroke="currentColor" stroke-width="1.5"/><circle cx="8" cy="8" r="1.6" fill="currentColor"/>';
const THUMB = '<path d="M1.5 7h2.6v7H1.5zM4.1 7.4 7.3 1.6c1.2-.1 2 .8 1.8 2L8.7 6h4c1 0 1.7.9 1.5 1.9l-1 4.8c-.2.8-.8 1.3-1.6 1.3H6.4c-.9 0-1.5-.3-2.3-.9" fill="none" stroke="currentColor" stroke-width="1.5" stroke-linejoin="round"/>';
function iconed(cls, svg, n, say, href) {
  const e = el(href ? 'a' : 'span', cls);
  e.innerHTML = `<svg viewBox="0 0 16 16" aria-hidden="true">${svg}</svg>`;
  if (n) e.append(String(n));
  e.setAttribute('aria-label', say); e.title = say;
  if (href) { e.href = href; e.target = '_blank'; e.rel = 'noopener'; } else e.setAttribute('role', 'img');
  return e;
}
// always there; its number only when the counts came (0 then is a real 0)
function issuesSign(x, href) {
  const n = countOf(counts, x.name).open, known = Object.keys(counts).length > 0;
  return iconed('app-issues', ISSUE, known ? String(n) : '', known ? (n === 1 ? t('1 open issue') : t`${n} open issues`) : t('Issues'), href);
}
// the two thumbs: one tap, one vote for each browser and app (lib/installs.js). The counts come hourly, so a vote cast
// in this visit is added by hand
const justCast = new Map();              // name -> 'up' | 'down'
function thumbs(x) {
  const make = dir => {
    const b = el('button', 'thumb' + (dir === 'down' ? ' down' : '')), mine = voteOf(x.name);
    const n = votesOf(counts, x.name)[dir] + (justCast.get(x.name) === dir ? 1 : 0);
    b.type = 'button';
    b.innerHTML = `<svg viewBox="0 0 16 16" aria-hidden="true">${THUMB}</svg>`;
    if (n) b.append(String(n));
    b.title = t`${dir === 'up' ? t('It works on my radio') : t('It does not work on my radio')}${mine ? (mine === dir ? t(' (your vote)') : t(' (you voted the other way)')) : ''}`;
    b.setAttribute('aria-label', t`${b.title}: ${n}`);
    b.setAttribute('aria-pressed', mine === dir);
    b.disabled = !!mine;
    b.onclick = async () => {
      justCast.set(x.name, dir);
      const sent = castVote(x.name, dir);        // marks the vote before it waits, so the redraw sees it
      group.replaceChildren(make('up'), make('down'));
      await sent;
    };
    return b;
  };
  const group = el('span', 'thumbs');
  group.append(make('up'), make('down'));
  return group;
}
function reports(x) {
  const p = el('p', 'app-reports');
  p.append(issuesSign(x, issuesUrl(x.name)), thumbs(x));
  return p;
}

// a feature the app uses and the radio's firmware has switched off: one line, and a button that opens the Features window with it ticked
function featureHelp(text, name) {
  const d = el('div', 'app-warn app-need'), go = el('button', 'primary', t('Turn it on'));
  go.type = 'button'; go.disabled = busy || !have || !!own;
  go.onclick = () => { $('a-sheet').close(); openOptions(name); };
  d.append(el('span', null, text), go);
  return d;
}

function card(x) {
  const c = el('article', 'app-card' + (picked.has(x.id) ? ' picked' : '')), b = el('div', 'app-body');
  const head = el('div', 'app-head');
  head.append(el('h3', null, x.title));
  const badge = x.move && x.mod.ver >= x.app.ver ? t('Can move') : x.moves ? t('Must move') : x.ours && x.state === 'old' ? t('Needs newer system') : BADGE[x.state];
  if (badge) head.append(el('span', 'badge ' + x.state, badge));
  if (x.exp) head.append(el('span', 'exp', t('experimental')));
  b.append(head, ...(x.warn ? [cardText('app-warn', x.warn)] : []), cardText('app-text', x.text));
  const bits = [t(x.cat)], now = verText(x.mod?.ver), then = verText(x.app.ver);
  if (x.state === 'update' && then && x.app.ver > (x.mod?.ver || 0)) bits.push(now ? `${now} → ${then}` : t`new version ${then}`);
  else if (now || then) bits.push(t`version ${now || then}`);
  if (x.app.size) bits.push(kb(x.app.size));
  const installs = tracked(x) ? installsOf(counts, x.name) : 0;
  if (installs) bits.push(installs === 1 ? t('1 install') : t`${installs.toLocaleString()} installs`);
  if (have?.shelf && x.mod) bits.push(x.mod.ext ? t('in the external flash') : t('in the main flash'));
  if (x.state === 'unknown') bits.push(x.app.id >= 30 ? t('not one of ours') : t('not in this version'));
  if (x.move) bits.push(t('moving it makes room in the main flash'));
  if (x.moves) bits.push(t('the apps of the external flash run in its place'));
  if (x.other) bits.push(t('built a little differently from the site\'s'));
  if (x.state === 'classic') b.append(featureHelp(t('Needs Classic Bluetooth. It is off on this radio.'), 'ENABLE_BT_CLASSIC'));
  else if (x.noFmtx && x.state !== 'old') b.append(featureHelp(t('FM broadcast is off on this radio.'), 'ENABLE_APP_FMTX'));
  if (x.bt) bits.push(t('needs a system built with Bluetooth'));
  const meta = el('p', 'app-meta', bits.join(' · '));
  meta.append(...appAuthor(x.author));
  b.append(meta);
  const side = el('div', 'app-side');       // the buttons, beside the picture
  if (tracked(x)) side.append(reports(x));
  if (x.sources) b.append(sourceChoice(x));
  const acts = el('div', 'app-acts');
  acts.append(...actions(x).map(a => a.button));
  if (acts.childNodes.length) side.append(acts);
  if (x.state === 'update') {
    const n = x.move ? [] : newsLines(x);
    if (n.length) head.after(el('p', 'app-new', t`New: ${n.join('. ')}`));
  }
  c.append(zoomable(appPicture(x), x.title), side, b);
  return c;
}

function render() {
  // Listen (remote.js): the system sends the sound by itself, the AUDIO LINK app is not needed for it
  document.getElementById('b-sound').hidden = !have;
  const list = apps(), box = $('a-cards');
  for (const id of [...picked.keys()]) if (!list.some(x => x.id === id && (picked.get(id) === 'remove' ? x.mod : x.state === 'available' || x.state === 'update' || x.state === 'old' || x.other || x.swap))) picked.delete(id);
  const p = have ? pending() : { system: false, ups: [] }, ups = p.ups, free = list.filter(x => x.state === 'available' && !x.zh);
  box.textContent = '';
  box.classList.toggle('no-radio', !have);
  const rows = list.filter(wanted);
  const byName = (a, b) => a.title.localeCompare(b.title), cats = CATS.filter(c => list.some(x => x.cat === c));
  const group = (title, r, more) => {
    const h = el('div', 'app-sec'), g = el('div', 'app-rows');
    h.append(el('h3', null, title));
    if (more) h.append(more);
    g.append(...r.map(row));
    box.append(h, g);
  };
  const toCat = (c, text) => {
    const e = el('button', '', text);
    e.type = 'button';
    e.onclick = () => { cat = c; show = 'all'; render(); scrollTo(0, 0); };
    return e;
  };
  const owners = [...new Set(list.filter(x => x.repo).map(x => x.from))].sort();
  const front = show === 'all' && !cat && !fresh && !search.trim();      // a few of each, all of one a tap away
  const theirs = show === 'all' && (!cat || cat.startsWith('by:'));
  if (theirs) for (const o of owners) {
    const r = rows.filter(x => x.from === o).sort(byName);
    if (r.length) group(t`${o}'s apps`, r);
  }
  for (const c of cats) {
    const r = rows.filter(x => x.cat === c && !(theirs && x.repo)).sort(byName);
    if (r.length) group(t(c), front ? r.slice(0, 3) : r, front && r.length > 3 ? toCat(c, t`All ${r.length} ›`) : null);
  }
  if (!rows.length) box.append(el('p', 'small', !version && !have ? '' : show === 'up' ? t('Nothing to update.') : t('Nothing here.')));
  $('a-cats').hidden = show !== 'all';
  $('a-cats').textContent = '';
  if (cat.startsWith('by:') && !owners.includes(cat.slice(3))) cat = '';
  $('a-cats').append(...['', ...owners.map(o => 'by:' + o), ...cats].map(c => {
    const by = c.startsWith('by:'), e = toCat(c, by ? t`${c.slice(3)}'s` : c ? t(c) : t('All'));
    e.append(el('b', null, String(by ? list.filter(x => x.from === c.slice(3)).length : c ? list.filter(x => x.cat === c).length : list.length)));
    e.setAttribute('aria-pressed', cat === c);
    return e;
  }));
  const not = el('button', '', t('Not installed'));          // beside the categories: only what the radio has not got
  not.type = 'button'; not.disabled = !have;
  not.setAttribute('aria-pressed', fresh && !!have);
  not.append(el('b', null, have ? String(list.filter(x => !x.mod && x.state !== 'builtin').length) : ''));
  not.onclick = () => { fresh = !fresh; render(); };
  $('a-cats').insertBefore(not, $('a-cats').children[1] || null);
  for (const [id, label, n] of [['all', t('Apps')], ['in', t('Installed'), list.filter(x => x.mod).length], ['up', t('Updates'), ups.length]]) {
    const b = $('f-' + id);
    b.textContent = have && n != null ? `${label} (${n})` : label;
    b.setAttribute('aria-pressed', show === id);
    b.disabled = !have && (id === 'in' || id === 'up');
  }
  for (const e of $('p-apps').querySelectorAll('[data-view]')) e.classList.toggle('away', !e.dataset.view.split(' ').includes(show));
  // the sheet shows the app as it is now
  const asked = linked && list.find(a => slug(a.name) === linked);
  if (asked) { opened = asked.id; linked = null; }
  const x = opened != null && list.find(a => a.id === opened);
  // closed: what it showed stays while it slides out
  if (x) $('a-sheet-body').replaceChildren(card(x)); else if ($('a-sheet').open) $('a-sheet').close();
  if (asked && !$('a-sheet').open) $('a-sheet').showModal();
  // the radio
  $('a-off').hidden = !!have; $('a-on').hidden = !have;
  if (have) {
    const room = APP_ROOM - (have.shelf ? RUN_KB : 0), used = have.mods.filter(m => !have.shelf || !inSlot(m)).reduce((a, m) => a + roomOf(m.size) / 1024, 0);
    const taken = m => m.sectors || Math.ceil((m.size + 256) / 4096), ext0 = have.ext.reduce((a, m) => a + taken(m), 0);
    let after = used, ext = ext0;
    for (const x of list) if (picked.has(x.id)) {
      const gone = picked.get(x.id) === 'remove';
      if (x.mod) x.mod.ext ? ext -= taken(x.mod) : after -= have.shelf && inSlot(x.mod) ? 0 : roomOf(x.mod.size) / 1024;
      if (!gone) x.ours ? ext += taken(x.app) : after += roomOf(x.app.size) / 1024;
    }
    $('a-fill').style.width = Math.min(100, 100 * after / room) + '%';
    $('a-space').textContent = t`Main flash: ${have.mods.length} apps, ${after} of ${room} KB.${have.shelf?.cache ? ' ' + t('The rest holds copies of installed apps, so they open at once.') : ''}`;
    $('a-ext').hidden = !have.shelf;
    if (have.shelf) {
      $('a-xfill').style.width = Math.min(100, 100 * ext / have.shelf.of) + '%';
      $('a-xspace').textContent = t`External flash: ${have.ext.filter(m => !(m.id === ZH_PACK.id && m.name === ZH_PACK.name)).length} apps, ${ext * 4} of ${have.shelf.of * 4} KB.`;
    }
    $('a-sysnow').textContent = t`System ${have.build} (${kindOf()?.toUpperCase() || t('unknown kind')})${have.batt >= 0 ? t`, battery ${have.batt} %.` : '.'}`;
  }
  $('a-all').disabled = busy || (!ups.length && !p.system);
  $('a-all').textContent = p.system ? t`Update all (system${ups.length ? ` + ${ups.length}` : ''})`
    : ups.length ? t`Update all (${ups.length})` : t('Up to date');
  $('a-all').hidden = !have || (!ups.length && !p.system);
  $('a-every').hidden = !have || free.length < 2 || show !== 'in';
  $('a-every').disabled = busy;
  $('a-every').textContent = t`Install others (${free.length})`;
  showNews(have ? newsOf(p) : []);
  // the Radio tab's card
  const release = have && index?.releases.find(r => r.sha === here()?.sha)?.tag;
  $('r-who').textContent = !have ? t('No radio connected') : t`UV-5R Mini, ${kindOf()?.toUpperCase() || t('unknown kind')}${have.batt >= 0 ? t`, battery ${have.batt} %` : ''}`;
  $('r-fw').textContent = have ? t`Firmware ${release || have.build}` : t('Firmware');
  $('r-new').textContent = p.system ? t('An update is ready.') : '';
  // what waits
  const n = picked.size, adds = [...picked.values()].filter(v => v === 'add').length;
  $('a-cart').hidden = !n || !have;
  if (n) $('a-cart-text').textContent = [adds && t`${adds} to install or update`, n - adds && t`${n - adds} to delete`].filter(Boolean).join(', ');
  $('a-apply').disabled = $('a-clear').disabled = busy;
  for (const id of ['a-sys', 'a-version', 'a-file', 'a-sysver']) $(id).disabled = busy || (id === 'a-sys' && !have);
  $('a-opts').disabled = busy || !have || !!own;   // a firmware.bin of one's own is built already
  systemLine();
}

const canSystem = () => !!(have && version && commit(version.sha));
function systemLine() {
  const branch = !own && branches.get($('a-sysver').value);
  if (have && branch) { $('a-sysline').textContent = t`Branch ${branch}: not released.`; return; }
  if (!have) { $('a-sysline').textContent = t('Connect a radio to see its version.'); return; }
  const h = here(), then = commit($('a-sysver').value);
  $('a-sysline').textContent = own ? t('Your own firmware.bin is chosen.') : !then ? '' : h?.sha === then.sha ? t('The radio has this version.')
    : h && h.time < then.time ? t('This version is newer than the radio\'s.') : h ? t('This version is older than the radio\'s.')
      : t('This site does not know that build.');
}

// --- doing things: one at a time, buttons off, the page's other polling stopped
async function run(fn, title = t('Updating the radio')) {
  if (busy || !link) return;
  busy = true; render(); working.begin(title, $('amsg').textContent);
  try { await fn(); } catch (e) {
    const notDone = t`Not done: ${e.message}`; msg(notDone, 'bad'); log(notDone);
    if (/memory in use/.test(e.message)) await foreignLook();
  }
  working.end();
  busy = false; $('abar').hidden = true; render();
}

// --- the apps area holds data Open did not write ("memory in use", module/shelf.h): what is there, a copy, and an erase
// behind a plain warning, a tick and MENU on the radio's own ERASE screen
let foreign = null;                      // the last look: {used, sectors}
async function foreignLook() {
  foreign = null;
  $('a-foreign').hidden = true;
  try { foreign = await scanArea(link); } catch (e) { log(t`Could not look at the apps area: ${e.message}`); return; }
  if (foreign.ours || !foreign.used) { foreign = null; return; }
  const at = foreign.sectors.map(a => a.toString(16).toUpperCase().padStart(6, '0'));
  log(t`Apps area: ${foreign.used} of 256 sectors hold data: ${at.join(' ')}`);
  $('a-fgn-ok').checked = false;
  $('a-fgn-erase').disabled = true;
  $('a-foreign').hidden = false;
  $('a-foreign').scrollIntoView({ block: 'center' });
}

function eraseArea() {
  return run(async () => {
    if (!foreign) throw new Error(t('look at the apps area first'));
    if (!$('a-fgn-ok').checked) throw new Error(t('tick the box first'));
    await menu(false, 0, 'ERASE APPS AREA', ['Channels and settings are kept.']);
    const t0 = Date.now(), say = () => msg(t`Erasing the old data: ${Math.round((Date.now() - t0) / 1000)} s. Keep the radio on and connected.`);
    say();
    $('abar').removeAttribute('value'); $('abar').hidden = false;     // no measure: the bars move until the radio answers
    working.wait();
    const tick = setInterval(say, 1000);
    try { await clearArea(link, foreign.used); } finally { clearInterval(tick); }
    log(t`Erased the apps area (${foreign.used} sectors)`);
    foreign = null;
    $('a-foreign').hidden = true;
    have = await radioInfo(link);
    have.sha = here()?.sha;
    msg(t('The old data is erased. Apps can be installed now.'), 'good');
  }, t('Erasing the old data'));
}

async function menu(system, n, label, notes = []) {
  await askRadio(link, system, n, label, notes);
  msg(t('Press MENU on the radio to go ahead.'));
  const r = await waitMenu(link, () => !!link);
  if (r !== 'go') { await bye(link); throw new Error(r === 'no' ? t('Later was chosen on the radio. Nothing changed.') : t('Nobody pressed MENU on the radio. Nothing changed.')); }
}

function sent(system, more = 0) {
  const later = more ? t` Then press MENU on it again for ${more} app update${more > 1 ? 's' : ''}: sent after, so their settings stay.` : '';
  msg(system ? t`Done. The radio restarts and installs; do not switch it off.${later}` : t('Done. The radio restarts.'), 'good');
  picked.clear();
  untilBack();
  setTimeout(() => after(system), 1500);
}

// the phone's screen stays on until the radio is back: it is reached again only with the page in sight
let back = () => {};
function untilBack() {
  back();
  const free = stayOn(), t = setTimeout(free, 120000);
  back = () => { clearTimeout(t); free(); };
}

// the picked changes: deletes first, then the rest, one restart
const applyNow = () => run(async () => {
  const list = apps().filter(x => picked.has(x.id));
  const gone = list.filter(x => picked.get(x.id) === 'remove').map(x => x.mod), add = list.filter(x => picked.get(x.id) === 'add');
  msg(t('Getting the apps…'));
  const mods = await getApps(add, gone);
  if (add.some(x => x.state === 'old')) {              // they need the newer system: it comes along
    const p = pending(), ups = p.ups.filter(x => picked.get(x.id) !== 'remove' && !add.includes(x));
    const more = await getApps(ups, gone);
    await menu(true, mods.length + more.length, version.name, newsOf({ ...p, ups: [...add, ...ups] }));
    await holding(async () => sendSystem(await buildSystem(version.sha), [...mods, ...more], gone), [...add, ...ups]);
    remember1([...add, ...ups]);
    counted(add);
    return;
  }
  await menu(false, list.length, list.length === 1 ? (gone.length ? 'DELETE ' : '') + list[0].name : mods.length ? version.name : 'DELETE APPS', mods.length ? newsOf({ system: false, ups: add }) : gone.length > 1 ? gone.map(m => m.name) : []);
  msg(mods.length ? t('Sending. Keep the radio on.') : t('Deleting.'));
  await install(link, have, null, { system: false, mods, removes: gone, log, progress: bar });
  remember1(add);
  counted(add);
  sent(false);
});
// the statistics: apps of ours that the radio did not have (lib/installs.js)
const counted = list => countApps(list.filter(x => !x.theirs && !x.zh && !x.mod).map(x => x.name));

// The bar at the bottom moves to the middle and becomes the progress window, its Apply button the progress bar. Where
// the browser cannot do that (no view transitions), or motion is off, the window just opens.
function apply() {
  if (busy || !link || !document.startViewTransition || matchMedia('(prefers-reduced-motion: reduce)').matches) return applyNow();
  const cart = $('a-cart'), go = $('a-apply'), named = [[cart, 'workbox'], [go, 'workgo']];
  const name = on => named.forEach(([e, n]) => { e.style.viewTransitionName = on ? n : ''; });
  document.documentElement.classList.add('morphing');
  name(true);
  const t = document.startViewTransition(() => {
    name(false);
    applyNow();                                  // not waited for: it opens the window at once
    working.progress(0, 1);
    const pop = document.querySelector('dialog.working');
    named.splice(0, 2, [pop, 'workbox'], [pop.querySelector('.bar'), 'workgo']);
    name(true);
  });
  t.finished.finally(() => { name(false); document.documentElement.classList.remove('morphing'); });
}

// opens an app on the radio without installing it: it takes no room and saves nothing
const runNow = x => run(async () => {
  msg(t('Getting the app…'));
  const [m] = await getApps([x], [], true);
  await menu(false, 1, 'RUN: ' + x.name);
  msg(t('Sending. Keep the radio on.'));
  await runOnce(link, m, { log, progress: bar });
  msg(t`${x.title} is open on the radio. It stays in the radio's menu until other apps need its place or you switch the radio off.`, 'good');
});

// apps of people's own (make.js, sources.js): built for this radio already
const ownRun = async fn => {
  if (!link || !have) throw new Error(t('connect a radio first'));
  if (busy) throw new Error(t('something else is being sent'));
  let failed = null;
  await run(async () => { try { await fn(); } catch (e) { failed = e; throw e; } });
  if (failed) throw failed;
};
const ownMenu = async (n, label, notes) => {
  await askRadio(link, false, n, label, notes);
  const r = await waitMenu(link, () => !!link);
  if (r !== 'go') { await bye(link); throw new Error(r === 'no' ? t('Later was chosen on the radio. Nothing changed.') : t('Nobody pressed MENU on the radio. Nothing changed.')); }
};
export const installOwn = (mods, say0, progress0) => ownRun(async () => {
  const say = (t, k) => { say0(t, k); working.say(t, k); }, progress = (a, b) => { progress0?.(a, b); working.progress(a, b); };
  const one = mods.length === 1, same = have.all.some(x => x.id === mods[0].id);
  await ownMenu(mods.length, one ? mods[0].name : `${mods.length} OWN APPS`, [...(one ? [same ? 'YOUR OWN APP AGAIN' : 'YOUR OWN APP'] : mods.slice(0, 4).map(m => m.name)), 'NOT CHECKED BY US']);
  say(t('Sending. Keep the radio on.'));
  await install(link, have, null, { system: false, mods, log, progress });
  say(t`${mods.map(m => m.name).join(', ')}: sent. Look in MENU, APPS after the restart.`, 'good');
  sent(false);
});
export const removeOwn = (mod, say0) => ownRun(async () => {
  const say = (t, k) => { say0(t, k); working.say(t, k); };
  await ownMenu(1, 'DELETE ' + mod.name, []);
  await install(link, have, null, { system: false, mods: [], removes: [mod], log });
  say(t`${mod.name} is out. The radio is restarting.`, 'good');
  sent(false);
});

// work that takes a while after MENU: the radio's screen stays open meanwhile
async function holding(fn, list) {
  const l = link, alive = setInterval(() => radioState(l).catch(() => {}), 10000);
  try { await fn(); remember1(list); } finally { clearInterval(alive); }
}

// The switches the radio's system was built with, as what differs from version v's defaults. known false: this page
// cannot tell (a build it did not make and whose name it cannot read).
async function radioSwitches(v) {
  let sw = null;
  const code = (/-c([0-9a-f]+)$/.exec(have.build || '') || [])[1];
  if (code && here()) {                    // the radio's own build name carries them
    const was = await loadVersion(BASE, index, here().sha, log);
    const its = cfgSwitches(was.features, code);
    if (its) sw = Object.fromEntries(Object.entries(its).filter(([k, x]) => x !== +was.features.find(f => f.name === k).default));
  }
  if (!sw) sw = (await recall(have.sum))?.switches;     // or this browser built it
  const known = !!sw;
  sw = { ...(sw || {}) };
  if ('caps' in have) for (const [k, bit] of [['ENABLE_BT_CLASSIC', 0x20], ['ENABLE_APP_FMTX', 0x100]]) {     // these two the radio says itself
    const f = v.features.find(x => x.name === k), on = have.caps & bit ? 1 : 0;
    if (f && on === +f.default) delete sw[k]; else sw[k] = on;
  }
  for (const k of Object.keys(sw)) if (!v.features.some(f => f.name === k)) delete sw[k];
  return { sw, known };
}

// Branches of the firmware's repository, listed when the Firmware page is opened. GitHub is asked, so it is as they are now
const branches = new Map();              // sha -> branch, of those picked
let listed = false;
async function github(path) {
  const r = await fetch(`https://api.github.com/repos/${index.repo}/${path}`, { headers: { Accept: 'application/vnd.github+json' } });
  if (!r.ok) throw new Error(r.status === 403 || r.status === 429 ? t('GitHub\'s hourly limit is used up: try again later') : 'GitHub: ' + r.status);
  return r.json();
}
async function listBranches() {
  await ready;
  if (listed || !index?.repo || !location.hash.startsWith('#radio/firmware')) return;
  listed = true;
  let names = index.branches || [];
  try { names = (await github('branches?per_page=100')).map(b => b.name); } catch { listed = false; }   // the site's list meanwhile
  let group = $('a-branches');
  if (!group) { group = el('optgroup'); group.id = 'a-branches'; group.label = t('Branches, not released'); $('a-sysver').append(group); }
  group.replaceChildren(...names.map(n => new Option(n, 'branch:' + n)));
}
addEventListener('hashchange', listBranches);
async function pickBranch(name) {
  const list = $('a-sysver');
  msg(t`Looking at branch ${name}…`);
  try {
    const sha = (await github('commits/' + encodeURIComponent(name))).sha;
    branches.set(sha, name);
    const label = `${name} (${sha.slice(0, 7)})`;            // its own line, so that the list shows the branch's name
    let o = [...$('a-branches').children].find(x => x.value === sha);
    if (!o) { o = new Option(label, sha); $('a-branches').prepend(o); }
    o.selected = true;
    msg('');
  } catch (e) { list.value = version?.sha || index.head; msg(t`Branch ${name}: ${e.message}.`, 'bad'); }
  render();
}

// chosen: the switches picked in Radio options; null: as the radio has them
async function buildSystem(sha = $('a-sysver').value, chosen = null) {
  if (own) return own;
  if (branches.has(sha) && !confirm(t`${branches.get(sha)} is a branch: not released and maybe never tried. If it does not start, the cable may not be able to reflash the radio. Build and send it?`))
    throw new Error(t('nothing was changed'));
  const v = await loadVersion(BASE, index, sha, log);
  if (!split(v)) throw new Error(t('that version is from before updates in parts: it needs a full cable update'));
  const sw = chosen || (await radioSwitches(v)).sw;
  const kind = kindOf();
  if (!kind) throw new Error(t('unknown kind of radio'));
  const name = buildName(index, v, cfgCode(v.features, sw));
  msg(t`Building ${name}. The first time downloads the compiler (21 MB).`);
  const r = await buildFirmware(BASE, v, sw, name, log, KINDS[kind].goal);
  await remember(r.bin, sw, v.sha);
  return r.bin;
}

// The system the radio runs, to patch against: this browser's own build of it if kept, else rebuilt here from the
// version its build name names. A rebuild has the same sources and compiler as the build it stands for, so a radio
// flashed somewhere else still takes a few KB of changes instead of the whole system (more than the stage holds).
const hx = n => (n >>> 0).toString(16).padStart(8, '0');
const say = (...a) => console.info('[update]', ...a);
async function runningSystem() {
  const kept = await recall(have.sum);
  if (kept) {
    say('base: this browser built the system the radio runs', hx(have.sum));
    return kept.sys;
  }
  const h = here(), kind = kindOf();
  say('no build of the radio\'s system in this browser:', {
    build: have.build, sum: hx(have.sum), layout: have.layout, kind: have.kind, api: have.api, siteVersion: h ? h.sha : null });
  if (!h || !kind) {
    say('the site cannot name that build (its name is not one of its versions): the whole system would have to go');
    return null;                     // a build the site cannot name: the whole system, as before
  }
  try {
    const v = await loadVersion(BASE, index, h.sha, log);
    if (!split(v)) {
      say('that version has no system of its own (from before updates in parts): no base');
      return null;                   // from before updates in parts
    }
    // which compiler and which switches built the image on the radio: its name ends -web-<id>-c<code> (versions.js
    // buildName; the code is web/lib/cfg.js)
    const tc = (/-web-([0-9a-f]{6,16})(?:-c[0-9a-f]+)?$/.exec(have.build || '') || [])[1] || '';
    if (tc && tc !== (index.toolchain || '') && !(index.toolchains || []).includes(tc)) {
      say(`the radio's build says compiler ${tc}; this site has ${index.toolchain || 'another one'} only`);
      log(t`The radio was built by compiler ${tc}, which this site does not carry (it has ${index.toolchain || t('another one')}), so it cannot rebuild that image. Flash the newest build once with the cable, or give this page the firmware.bin the radio runs.`);
      return null;
    }
    // The name is in the image's system header (src/app/version.c: .syshead.build), so the rebuild has to carry the
    // radio's own name, not today's: a radio flashed before names carried the compiler (`v1.0.21-web`) built with
    // `v1.0.21-web-9269a36c` would differ in that one string and never match.
    const cfg = (/-c([0-9a-f]+)$/.exec(have.build || '') || [])[1] || '';
    const sw = cfg ? cfgSwitches(v.features, cfg) : null;
    if (cfg && !sw) say('the build settings code is not one this version makes:', cfg);
    const rb = have.build || buildName(index, v, cfgCode(v.features, sw || {}));
    say('rebuilding it:', { version: v.sha, name: rb, compiler: tc || 'the site\'s', from: v.from || 'site',
      switches: sw || 'the version\'s own features.mk' });
    msg(t('Rebuilding the system this radio runs, to send only what changed.'));
    const r = await buildFirmware(BASE, v, sw || {}, rb, log, KINDS[kind].goal, tc);
    const sys = systemOf(r.bin), sum = sys && sectorSum(sys);
    say('rebuilt:', { system: sys ? sys.length : 0, sum: sum ? hx(sum) : null, radio: hx(have.sum),
      same: sum === have.sum, nameInImage: sys ? headOf(sys).build : null, layoutInImage: sys ? headOf(sys).layout : null });
    if (!sum || sum !== have.sum) {       // other switches, or not our build: no base
      say('the rebuild is not the system the radio runs (the sums differ): the whole system would have to go');
      log(t`The rebuild of ${rb} has system ${sum ? hx(sum) : t('(none)')} but the radio runs ${hx(have.sum)}: sending the whole system instead.`);
      return null;
    }
    await remember(r.bin, sw || {}, v.sha);
    return sys;
  } catch (e) {
    say('rebuilding it failed:', e);
    log(t`Could not rebuild the system this radio runs (${e.message}): sending the whole system instead.`);
    return null;
  }
}

// mods: the site's own builds of the apps to send (null: what differs in the image)
async function sendSystem(image, mods = null, removes = []) {
  const c = compare(have, image), old = c.system ? await runningSystem() : null;
  const all = mods || c.changed, split = c.system ? holdBack(have, all, here()) : { now: all, held: [] };
  held = new Set(split.held.map(m => m.id));
  msg(t('Sending. Keep the radio on.'));
  await install(link, have, c, { system: c.system, mods: split.now, removes, old, log, progress: bar });
  // counted when the radio comes back running it (connected), not when it was only sent
  if (c.system) keep('uv5r-updating', 'now', { sum: sectorSum(c.sys), kind: kindOf(), at: Date.now() });
  sent(c.system, split.held.length);
}

const updateSystem = (chosen = null) => run(async () => {
  const image = await buildSystem(undefined, chosen), c = compare(have, image), p = pending();
  const site = !own && version?.sha === p.sha;          // the apps come as the site has them, so nothing is left to update after
  const ups = site ? apps().filter(x => x.mod && (x.state === 'update' || (x.state === 'old' && !x.ours))) : [];
  // FM RADIO comes from the image when transmit is in it or goes out of it (Radio options): its version is the same then
  const fm = site && c.changed.find(m => m.id === 0), tx = fm && (await fmTx() || !!+(chosen?.ENABLE_APP_FMTX || 0));
  if (tx) ups.splice(0, ups.length, ...ups.filter(x => x.app.id !== 0));
  const n = site ? ups.length + (tx ? 1 : 0) : c.changed.length;
  if (!c.system && !n) { msg(t('The radio has exactly this already.'), 'good'); return; }
  const mods = site ? [...await getApps(ups), ...(tx ? [fm] : [])] : null;
  await menu(c.system, n, c.head.build.slice(0, 20), own ? [] : newsOf({ ...p, system: c.system, ups }));
  await sendSystem(image, mods);
  remember1(ups);
});

// --- Radio options: the version chosen under System, built with other switches, and what changed sent
let opts = null;                         // while the window is open: {sw, list}
async function openOptions(want = '') {       // want: a switch to turn on, already ticked
  if (busy || !have || own) return;
  try {
    if (want) {                          // for an app: not with a system older than the radio's, which may not run it
      const m = market?.versions.filter(o => (o.api & 0xFFFF) >= (have.api & 0xFFFF)).pop();
      const at = market?.versions.find(o => $('a-sysver').value === o.sha);
      if (m && (!at || (at.api & 0xFFFF) < (have.api & 0xFFFF)) && [...$('a-sysver').options].some(o => o.value === m.sha)) $('a-sysver').value = m.sha;
    }
    const v = await loadVersion(BASE, index, $('a-sysver').value, log);
    if (!split(v)) throw new Error(t('that version is from before updates in parts: it needs a full cable update'));
    const { sw, known } = await radioSwitches(v), list = v.features.filter(f => !isApp(f));
    if (!list.length) throw new Error(t('that version has no switches'));
    opts = { sw, list };
    $('a-optver').textContent = t`Builds ${$('a-sysver').selectedOptions[0]?.text || v.sha.slice(0, 7)} with these and sends what changed. The radio asks first.`;
    $('a-optwarn').textContent = t('This page cannot tell how the radio was built. The boxes show the usual settings: check them all.');
    $('a-optwarn').hidden = known;
    renderSwitches($('a-optlist'), list, f => +(sw[f.name] ?? f.default), 'o');
    for (const [name, what] of [['ENABLE_BT_LE', t('Off: only the cable can reach the radio afterwards.')],
      ['ENABLE_REMOTE', t('Off: this page cannot reach the radio afterwards. Only a full cable update brings it back.')]]) {
      const needs = document.querySelector('#od-' + name + ' .needs');
      if (needs) needs.textContent = what;
    }
    $('a-optpop').showModal();
    const box = want && $('ot-' + want);
    if (box) { box.checked = true; box.dispatchEvent(new Event('change', { bubbles: true })); if (known) box.closest('[id^="od-"]')?.scrollIntoView({ block: 'center' }); else $('a-optver').scrollIntoView(); }   // not known: the warning at the top has to be read
    else if (want) $('a-optwarn').after(el('p', 'msg warn', t('This version has no such switch: choose a newer one under System.')));
  } catch (e) { msg(t`Radio options: ${e.message}`, 'bad'); }
}
function sendOptions() {
  $('a-optpop').close();
  if (!opts || busy || !have) return;
  const sw = { ...opts.sw };
  for (const f of opts.list) {
    const input = $('ot-' + f.name), value = f.values ? +input.value : input.checked ? 1 : 0;
    if (value === +f.default) delete sw[f.name];
    else sw[f.name] = value;
    if (f.name === 'ENABLE_BT_LE' && value) delete sw.ENABLE_APP_FM;   // Bluetooth needs its libraries (features.mk)
  }
  opts = null;
  updateSystem(sw);
}

// the newest system and every app update in one go: one MENU press, one restart
async function installAll(p) {
  held = new Set();
  const mods = await getApps(p.ups);
  if (p.system) {
    await holding(async () => sendSystem(await buildSystem(p.sha), mods), p.ups);
    return;
  }
  msg(t('Sending. Keep the radio on.'));
  await install(link, have, null, { system: false, mods, log, progress: bar });
  remember1(p.ups);
  sent(false);
}
const updateAll = () => run(async () => {
  const p = pending();
  await menu(p.system, p.ups.length, p.name, newsOf(p));
  await installAll(p);
});

// --- the radio's own UPDATE AVAILABLE screen, when it connects and the site has something newer
// A radio of an older flash layout than the newest version's: only the cable takes it across.
const CABLE = t('Needs one full cable update: PTT-A and = at power-on, then Build and flash.');
async function offer() {
  if (!index || !market) return;
  if (have && market.versions.some(v => v.layout > have.layout)) { msg(CABLE, 'warn'); return; }
  const p = pending(), { system: newer, ups, name } = p;
  if (!newer && !ups.length) { msg(''); return; }
  const before = sentBefore(), stuck = ups.filter(x => before.includes(sentKey(x)));
  if (!newer && stuck.length === ups.length) {         // sent already, and the radio still has the old one: don't nag
    msg(t`${stuck.map(x => x.title).join(', ')}: sent before, the radio still has the old one. Try again.`, 'bad');
    return;
  }
  let later = {};
  try { later = JSON.parse(localStorage.getItem('uv5r-later') || '{}'); } catch { /* */ }
  const what = [newer && t`Version ${name} is out`, ups.length && t`${ups.length} app${ups.length > 1 ? 's have' : ' has'} an update`].filter(Boolean).join(', ');
  if (later[name] && Date.now() - later[name] < DAY) { msg(t`${what}. You chose later on the radio today.`); return; }
  msg(t`${what}. Press MENU on the radio to install.`);
  const l = link, free = stayOn();                     // looking at the radio, not at the phone
  let r = 'gone';
  try {
    await askRadio(l, newer, ups.length, name, newsOf(p));
    r = await waitMenu(l, () => link === l && !busy, 90000);
  } finally { free(); }
  if (r === 'no') { try { localStorage.setItem('uv5r-later', JSON.stringify({ [name]: Date.now() })); } catch { /* */ } msg(t('Later was chosen on the radio.')); }
  if (link !== l || busy) return;
  if (r !== 'go') { await bye(l); return; }
  await run(() => installAll(p));
}

// --- start, link up, link down
const ready = (async () => {
  try { index = await loadIndex(BASE); } catch { /* a bare copy of the site */ }
  try { market = await loadMarket(BASE); market.versions = market.versions.filter(v => v.layout >= GOOD_LAYOUT); } catch (e) { msg(e.message + '.'); }
  try {
    const site = await loadOurs(BASE);
    ours = site.apps;
    newerOurs(site).then(n => {          // the repository has newer ones: a moment later
      if (!n) return;
      const was = new Map(site.apps.map(a => [a.name, a.sum]));
      ours = n.apps.map(a => ({ ...a, fresh: was.get(a.name) !== a.sum }));
      render();
      document.dispatchEvent(new Event('our-apps'));
    });
    document.dispatchEvent(new Event('our-apps'));
  } catch { /* a bare copy of the site */ }
  const pick = market?.versions.find(v => v.release) || market?.versions[0] || null;
  version = pick;
  for (const v of market?.versions || []) {
    const text = v.release ? `${v.name} (${v.date})` : t`${v.name} (${v.date}), newest, not released`;
    $('a-version').append(new Option(text, v.sha));
  }
  $('a-version').value = version?.sha || '';
  $('a-verrow').hidden = (market?.versions.length || 0) < 2;
  for (const c of index?.commits || []) {
    const rel = index.releases.find(r => r.sha === c.sha);
    $('a-sysver').append(new Option(rel ? `${rel.tag} (${rel.date})` : `${c.sha.slice(0, 7)} (${c.date}) ${c.subject.slice(0, 50)}`, c.sha));
  }
  $('a-sysver').value = version?.sha || index?.head || '';
  setTimeout(listBranches);
  render();
  loadCounts().then(c => { counts = c; render(); });
  if (index) setTimeout(() => prefetchToolchain(BASE), 3000);   // once the page is up
})();

export async function connected(l, restarted) {
  link = l; after = restarted; have = foreign = null; picked.clear();
  $('a-foreign').hidden = true;
  await ready;
  try { have = await radioInfo(l); } catch {
    if (link !== l) return;
    msg(t('This build cannot change apps yet. Flash a current build by cable once.'));
    render();
    return;
  }
  if (link !== l) return;
  have.sha = here()?.sha;                 // for a version the market has no built apps of
  const up = kept('uv5r-updating').now;
  if (up && up.sum === have.sum && Date.now() - up.at < DAY) { keep('uv5r-updating', 'now', null); countInstall('update', up.kind); }
  // the numbers apps with modes have here: one deleted and installed again gets its own back, and channels keep their mode
  have.last = kept('uv5r-mode-ids');
  for (const m of have.ext) if (have.last[m.name] !== m.id && appModes().some(k => k.app === m.name)) keep('uv5r-mode-ids', m.name, have.last[m.name] = m.id);
  if (have.layout < GOOD_LAYOUT) {
    have = null;
    msg(t('This build writes apps to the wrong place. Flash the newest build by cable once.'), 'bad');
    render();
    return;
  }
  render();
  offer().catch(e => { if (link === l) msg(e.message); });   // holds the screen itself while it asks
  back();
}

export function disconnected() { fresh = false; link = have = foreign = opts = null; $('a-optpop').close(); picked.clear(); msg(''); $('a-foreign').hidden = true; render(); }

for (const id of ['all', 'in', 'up']) $('f-' + id).addEventListener('click', () => { show = id; if (id === 'all') cat = ''; render(); scrollTo(0, 0); });
$('a-sheet-close').addEventListener('click', () => $('a-sheet').close());
$('a-sheet').addEventListener('click', e => { if (e.target === $('a-sheet')) $('a-sheet').close(); });   // a tap beside it
swipeAway($('a-sheet'));
swipeAway($('listen-sheet'));                           // remote.js's drawer, the same way
$('a-sheet').addEventListener('close', () => {
  opened = null;
  if (history.state?.drawer) history.back(); else if (linkedApp()) address('#apps');
});
addEventListener('popstate', () => {          // Back: the large picture first, then the drawer
  const zoom = document.querySelector('dialog.zoom');
  if (zoom && !history.state?.zoom) zoom.click();
  else if (!history.state?.drawer && $('a-sheet').open) $('a-sheet').close();
});
addEventListener('hashchange', () => {
  linked = linkedApp();
  if (linked) render(); else if ($('a-sheet').open) $('a-sheet').close();
});
$('a-search').addEventListener('input', e => { search = e.target.value; render(); });
$('a-apply').addEventListener('click', apply);
$('a-clear').addEventListener('click', () => { picked.clear(); render(); });
$('a-all').addEventListener('click', updateAll);
$('a-every').addEventListener('click', () => { for (const x of apps()) if (x.state === 'available' && !x.zh) picked.set(x.id, 'add'); render(); });
$('a-version').addEventListener('change', e => { version = market.versions.find(v => v.sha === e.target.value); picked.clear(); render(); });
$('a-sysver').addEventListener('change', e => {
  own = null; $('a-file').value = '';
  if (e.target.value.startsWith('branch:')) pickBranch(e.target.value.slice(7)); else render();
});
$('a-sys').addEventListener('click', () => updateSystem());
$('a-opts').addEventListener('click', () => openOptions());
$('a-optclose').addEventListener('click', () => $('a-optpop').close());
$('a-optsend').addEventListener('click', sendOptions);
$('a-fgn-ok').addEventListener('change', e => { $('a-fgn-erase').disabled = !e.target.checked; });
$('a-fgn-erase').addEventListener('click', eraseArea);
$('a-file').addEventListener('change', async e => {
  const f = e.target.files[0];
  own = null;
  if (!f) { render(); return; }
  const img = new Uint8Array(await f.arrayBuffer()), sys = systemOf(img);
  if (have && sys && sectorSum(sys) === have.sum) {      // the image the radio runs: a base, not an install
    await remember(img, {}, null);
    say('base: the firmware.bin the user chose is the system the radio runs', hx(have.sum));
    msg(t('That is the firmware.bin the radio runs: the update sends only what changed.'), 'good');
    render();
    return;
  }
  own = img;
  render();
});

// the drawer follows a finger (or the mouse) down, and closes when let go far enough or fast; else it goes back
function swipeAway(sheet) {
  let from = null, when = 0, down = 0, dragged = false;
  const start = (y, e) => { if (sheet.scrollTop <= 0 && !e.target.closest('input, canvas')) { from = y; when = performance.now(); down = 0; dragged = false; } };   // a slider or the equalizer is not a swipe
  const move = (y, e) => {
    if (from === null) return;
    down = Math.max(0, y - from);
    if (!dragged && down < 6) return;
    dragged = true;
    if (e.cancelable) e.preventDefault();                  // the page must not scroll or select meanwhile
    sheet.style.transition = 'none';
    sheet.style.translate = `0 ${down}px`;
  };
  const stop = () => {
    if (from === null) return;
    from = null;
    if (!dragged) return;
    sheet.style.transition = sheet.style.translate = '';
    if (down > sheet.offsetHeight / 4 || down / (performance.now() - when) > 0.6) sheet.close();
  };
  sheet.addEventListener('touchstart', e => start(e.touches[0].clientY, e), { passive: true });
  sheet.addEventListener('touchmove', e => move(e.touches[0].clientY, e), { passive: false });
  sheet.addEventListener('touchend', stop);
  sheet.addEventListener('touchcancel', stop);
  sheet.addEventListener('mousedown', e => { if (!e.button) start(e.clientY, e); });
  addEventListener('mousemove', e => move(e.clientY, e));
  addEventListener('mouseup', stop);
  // letting go of a drag is not a tap on what is under it
  sheet.addEventListener('click', e => { if (dragged) { e.stopPropagation(); e.preventDefault(); dragged = false; } }, true);
}

// a tap on the drawer's screenshot: it grows from where it is to the middle of the screen; a tap anywhere puts it back
function zoomable(pic, title) {
  if (pic.tagName !== 'IMG') return pic;          // a drawn tile has nothing more to show
  pic.tabIndex = 0;
  pic.setAttribute('role', 'button');
  pic.title = t('Look closer');
  const open = () => {
    const box = el('dialog', 'zoom'), big = el('img');
    big.src = pic.src; big.alt = pic.alt || title;
    box.append(big);
    document.body.append(box);
    box.showModal();
    history.pushState({ ...history.state, zoom: true }, '');
    // from the small picture's place and size to its own
    const small = () => {
      const a = pic.getBoundingClientRect(), b = big.getBoundingClientRect();
      return `translate(${a.x + a.width / 2 - b.x - b.width / 2}px, ${a.y + a.height / 2 - b.y - b.height / 2}px) scale(${a.width / b.width})`;
    };
    const still = matchMedia('(prefers-reduced-motion: reduce)').matches, how = { duration: still ? 0 : 250, easing: 'cubic-bezier(.2, .8, .2, 1)' };
    big.animate([{ transform: small() }, { transform: 'none' }], how);
    let going = false;
    const close = e => {
      e.preventDefault();
      if (going) return;
      going = true;
      if (history.state?.zoom) history.back();
      box.classList.add('going');
      big.animate([{ transform: 'none' }, { transform: pic.isConnected ? small() : 'scale(.5)' }], { ...how, fill: 'forwards' })
        .finished.then(() => { box.close(); box.remove(); });
    };
    box.addEventListener('click', close);
    box.addEventListener('cancel', close);          // Escape
  };
  pic.addEventListener('click', open);
  pic.addEventListener('keydown', e => { if (e.key === 'Enter' || e.key === ' ') { e.preventDefault(); open(); } });
  return pic;
}
