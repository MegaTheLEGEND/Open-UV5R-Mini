// The Apps tab of remote.html: every app there is, with or without a radio; what is in the connected radio, what has an
// update, adding and removing, and the system's own update. remote.js owns the link and calls connected() and
// disconnected(). See docs/PATCH-UPDATE.md.
import { buildFirmware } from './lib/build.js';
import { loadIndex, loadVersion, buildName } from './lib/versions.js';
import { remember, recall } from './lib/buildcache.js';
import { loadMarket, fetchApp, shelf } from './lib/market.js';
import { roomOf } from './lib/patch.js';
import { APP_ROOM, appPicture } from './lib/appinfo.js';
import { KINDS } from './lib/ufw.js';
import { radioInfo, askRadio, waitMenu, radioState, bye, compare, install, commitOf } from './lib/updater.js';

const $ = id => document.getElementById(id);
const BASE = new URL('.', import.meta.url).href;
const DAY = 24 * 3600 * 1000;
let link = null, have = null, index = null, market = null, version = null, busy = false, own = null;
let after = () => {};                    // what to do when the radio restarts (remote.js)
let show = 'all', search = '';
const picked = new Map();                // app id -> 'add' | 'remove': changes waiting to be sent in one go
export const updating = () => busy;

function el(tag, cls, text) { const e = document.createElement(tag); if (cls) e.className = cls; if (text != null) e.textContent = text; return e; }
function msg(t, kind = '') { for (const id of ['amsg', 'upmsg']) { $(id).textContent = t; $(id).className = 'msg ' + kind; } }
function log(t) { const l = $('alog'); l.textContent += t + '\n'; l.scrollTop = l.scrollHeight; }
function bar(a, b) { $('abar').hidden = false; $('abar').max = b; $('abar').value = a; }
const kb = n => (n / 1024).toFixed(1) + ' KB';
const split = v => 'src/module/map.h' in v.files;
const kindOf = () => Object.keys(KINDS).find(k => KINDS[k].kind === have?.kind);

// --- the shelf
const BADGE = { installed: 'Installed', update: 'Update', available: '', old: 'Needs the newer system', builtin: 'Part of the system', unknown: 'Installed' };

function wanted(x) {
  const t = search.trim().toLowerCase();
  if (t && !`${x.title} ${x.name} ${x.cat} ${x.text}`.toLowerCase().includes(t)) return false;
  return show === 'all' || (show === 'in' && x.mod) || (show === 'up' && (x.state === 'update' || (x.state === 'old' && x.mod))) || (show === 'out' && !x.mod && x.state !== 'builtin');
}

function card(x) {
  const c = el('article', 'app-card' + (picked.has(x.id) ? ' picked' : '')), b = el('div', 'app-body');
  const head = el('div', 'app-head');
  head.append(el('h3', null, x.title));
  const badge = BADGE[x.state];
  if (badge) head.append(el('span', 'badge ' + x.state, badge));
  if (x.exp) head.append(el('span', 'exp', 'experimental'));
  b.append(head, el('p', 'app-text', x.text));
  const bits = [x.cat];
  if (x.app.size) bits.push(kb(x.app.size));
  if (x.state === 'unknown') bits.push('not in this version');
  if (x.bt) bits.push('needs a system built with Bluetooth');
  b.append(el('p', 'app-meta', bits.join(' · ')));
  const acts = el('div', 'app-acts');
  const btn = (text, what, primary) => {
    const on = picked.get(x.id) === what, e = el('button', primary && !on ? 'primary' : '', on ? 'Undo' : text);
    e.type = 'button'; e.disabled = busy || !have;
    if (!have) e.title = 'Connect a radio first';
    e.setAttribute('aria-label', (on ? 'Undo: ' : '') + text + ' ' + x.title);
    e.onclick = () => { on ? picked.delete(x.id) : picked.set(x.id, what); render(); };
    acts.append(e);
  };
  if (x.state === 'available') btn('Install', 'add', true);
  if (x.state === 'update') btn('Update', 'add', true);
  if (x.mod) btn('Delete', 'remove');
  if (acts.childNodes.length) b.append(acts);
  c.append(appPicture(x), b);
  return c;
}

function render() {
  const list = shelf(version, have), box = $('a-cards');
  for (const id of [...picked.keys()]) if (!list.some(x => x.id === id && (picked.get(id) === 'remove' ? x.mod : x.state === 'available' || x.state === 'update'))) picked.delete(id);
  const ups = list.filter(x => x.state === 'update');
  box.textContent = '';
  box.classList.toggle('no-radio', !have);
  const rows = list.filter(wanted);
  const order = ['Tools', 'Listen', 'Digital', 'Games', 'Bluetooth', 'Other'];
  for (const cat of order) {
    const r = rows.filter(x => x.cat === cat);
    if (!r.length) continue;
    box.append(el('h3', 'sub-h', cat));
    const g = el('div', 'app-grid');
    g.append(...r.map(card));
    box.append(g);
  }
  if (!rows.length) box.append(el('p', 'small', !version && !have ? '' : show === 'up' ? 'Nothing to update.' : 'Nothing here.'));
  for (const [id, t, n] of [['all', 'All', list.length], ['in', 'Installed', list.filter(x => x.mod).length], ['up', 'Updates', ups.length], ['out', 'Not installed', list.filter(x => !x.mod && x.state !== 'builtin').length]]) {
    const b = $('f-' + id);
    b.textContent = have || id === 'all' ? `${t} (${n})` : t;
    b.setAttribute('aria-pressed', show === id);
    b.disabled = !have && id !== 'all';
  }
  // the radio
  $('a-off').hidden = !!have; $('a-on').hidden = !have;
  if (have) {
    const used = have.mods.reduce((a, m) => a + roomOf(m.size) / 1024, 0);
    let after = used;
    for (const x of list) if (picked.has(x.id)) {
      if (picked.get(x.id) === 'remove') after -= roomOf(x.mod.size) / 1024;
      else after += (roomOf(x.app.size) - (x.mod ? roomOf(x.mod.size) : 0)) / 1024;
    }
    $('a-fill').style.width = Math.min(100, 100 * after / APP_ROOM) + '%';
    $('a-space').textContent = `${have.mods.length} apps, ${after} of ${APP_ROOM} KB. System ${have.build} (${kindOf()?.toUpperCase() || 'unknown kind'})` + (have.batt >= 0 ? `, battery ${have.batt} %.` : '.');
  }
  $('a-all').disabled = busy || !ups.length;
  $('a-all').textContent = ups.length ? `Update all apps (${ups.length})` : 'All apps up to date';
  $('a-all').hidden = !have;
  // what waits
  const n = picked.size, adds = [...picked.values()].filter(v => v === 'add').length;
  $('a-cart').hidden = !n || !have;
  $('a-cart-text').textContent = [adds && `${adds} to install or update`, n - adds && `${n - adds} to delete`].filter(Boolean).join(', ');
  $('a-apply').disabled = $('a-clear').disabled = busy;
  for (const id of ['a-sys', 'a-version', 'a-file', 'a-sysver']) $(id).disabled = busy || (id === 'a-sys' && !have);
  systemLine();
}

function systemLine() {
  if (!have) { $('a-sysline').textContent = 'Connect a radio to see its version.'; return; }
  const here = index && commitOf(index, have.build), sha = $('a-sysver').value, then = index?.commits.find(c => c.sha === sha);
  $('a-sysline').textContent = own ? 'Your own firmware.bin is chosen.' : !then ? '' : here?.sha === then.sha ? 'The radio has this version.'
    : here && here.time < then.time ? 'This version is newer than the radio\'s.' : here ? 'This version is older than the radio\'s.'
      : 'The site does not know the radio\'s build, so it can\'t tell which is newer.';
}

// --- doing things: one at a time, buttons off, the page's other polling stopped
async function run(fn) {
  if (busy || !link) return;
  busy = true; render();
  try { await fn(); } catch (e) { msg(e.message, 'bad'); log(e.message); }
  busy = false; $('abar').hidden = true; render();
}

async function menu(system, n, label) {
  await askRadio(link, system, n, label);
  msg('Press MENU on the radio to go ahead.');
  const r = await waitMenu(link, () => !!link);
  if (r !== 'go') { await bye(link); throw new Error(r === 'no' ? 'Later was chosen on the radio. Nothing changed.' : 'Nobody pressed MENU on the radio. Nothing changed.'); }
}

function sent(system) {
  msg('Done. The radio is restarting' + (system ? ' and puts the new system in, which takes up to a minute. Don\'t turn it off.' : '.'), 'good');
  picked.clear();
  setTimeout(() => after(system), 1500);
}

// the picked changes: deletes first, then the rest, one restart
const apply = () => run(async () => {
  const list = shelf(version, have).filter(x => picked.has(x.id));
  const gone = list.filter(x => picked.get(x.id) === 'remove').map(x => x.mod), add = list.filter(x => picked.get(x.id) === 'add');
  msg('Getting the apps...');
  const mods = await Promise.all(add.map(x => fetchApp(BASE, version.sha, x.app)));
  await menu(false, list.length, list.length === 1 ? (gone.length ? 'DELETE ' : '') + list[0].name : mods.length ? version.name : 'DELETE APPS');
  msg('Sending. Leave the radio on and the link open.');
  await install(link, have, null, { system: false, mods, removes: gone, log, progress: bar });
  sent(false);
});

async function buildSystem() {
  if (own) return own;
  const v = await loadVersion(BASE, index, $('a-sysver').value, log);
  if (!split(v)) throw new Error('that version is from before updates in parts: it needs a full cable update');
  const old = await recall(have.sum);      // the switches this radio's system was built with, if this browser built it
  const sw = { ...(old?.switches || {}) };
  for (const k of Object.keys(sw)) if (!v.features.some(f => f.name === k)) delete sw[k];
  const kind = kindOf();
  if (!kind) throw new Error('unknown kind of radio');
  msg('Building ' + buildName(index, v) + ' in this browser. The first time downloads the compiler (21 MB).');
  const r = await buildFirmware(BASE, v, sw, buildName(index, v), log, KINDS[kind].goal);
  await remember(r.bin, sw, v.sha);
  return r.bin;
}

async function sendSystem(image) {
  const c = compare(have, image), old = await recall(have.sum);
  msg('Sending. Leave the radio on and the link open.');
  await install(link, have, c, { system: c.system, mods: c.changed, old: old?.sys, log, progress: bar });
  sent(c.system);
}

const updateSystem = () => run(async () => {
  const image = await buildSystem(), c = compare(have, image);
  if (!c.system && !c.changed.length) { msg('The radio has exactly this already.', 'good'); return; }
  await menu(c.system, c.changed.length, c.head.build.slice(0, 20));
  await sendSystem(image);
});

// --- the radio's own UPDATE AVAILABLE screen, when it connects and the site has something newer
async function offer() {
  if (!index || !market) return;
  const sha = $('a-sysver').value, here = commitOf(index, have.build), then = index.commits.find(c => c.sha === sha);
  const newer = !!(here && then && here.sha !== then.sha && here.time < then.time && market.versions.some(v => v.sha === sha));
  const ups = shelf(version, have).filter(x => x.state === 'update');
  if (!newer && !ups.length) { msg(here ? 'The radio has the newest version.' : 'Connected.', 'good'); return; }
  const name = market.versions.find(v => v.sha === (newer ? sha : version.sha))?.name || '';
  let later = {};
  try { later = JSON.parse(localStorage.getItem('uv5r-later') || '{}'); } catch { /* */ }
  const what = [newer && `Version ${name} is out`, ups.length && `${ups.length} app${ups.length > 1 ? 's have' : ' has'} an update`].filter(Boolean).join(', ');
  if (later[name] && Date.now() - later[name] < DAY) { msg(`${what}. You chose later on the radio today.`); return; }
  msg(`${what}. The radio is asking too: press MENU on it to install everything.`);
  await askRadio(link, newer, newer ? 0 : ups.length, name);
  const l = link, r = await waitMenu(l, () => link === l && !busy, 90000);
  if (r === 'no') { try { localStorage.setItem('uv5r-later', JSON.stringify({ [name]: Date.now() })); } catch { /* */ } msg('Later was chosen on the radio.'); }
  if (link !== l || busy) return;
  if (r !== 'go') { await bye(l); return; }
  await run(async () => {
    const alive = setInterval(() => radioState(l).catch(() => {}), 10000);   // the radio's screen stays open meanwhile
    try {
      if (newer) { const image = await buildSystem(); clearInterval(alive); await sendSystem(image); return; }
      const mods = await Promise.all(ups.map(x => fetchApp(BASE, version.sha, x.app)));
      clearInterval(alive);
      await install(l, have, null, { system: false, mods, log, progress: bar });
      sent(false);
    } finally { clearInterval(alive); }
  });
}

// --- start, link up, link down
const ready = (async () => {
  try { index = await loadIndex(BASE); } catch { /* a bare copy of the site */ }
  try { market = await loadMarket(BASE); } catch (e) { msg(e.message + '.'); }
  const pick = market?.versions.find(v => v.release) || market?.versions[0] || null;
  version = pick;
  for (const v of market?.versions || []) {
    const text = `${v.name} (${v.date})${v.release ? '' : ', newest, not released'}`;
    $('a-version').append(new Option(text, v.sha));
  }
  $('a-version').value = version?.sha || '';
  $('a-verrow').hidden = (market?.versions.length || 0) < 2;
  for (const c of index?.commits || []) {
    const rel = index.releases.find(r => r.sha === c.sha);
    $('a-sysver').append(new Option(rel ? `${rel.tag} (${rel.date})` : `${c.sha.slice(0, 7)} (${c.date}) ${c.subject.slice(0, 50)}`, c.sha));
  }
  $('a-sysver').value = version?.sha || index?.head || '';
  render();
})();

export async function connected(l, restarted) {
  link = l; after = restarted; have = null; picked.clear();
  await ready;
  try { have = await radioInfo(l); } catch {
    if (link !== l) return;
    msg('Connected, but this radio\'s firmware can\'t change its apps yet. Put a current build on with the cable once (Build and flash), then come back.');
    render();
    return;
  }
  if (link !== l) return;
  render();
  offer().catch(e => { if (link === l) msg(e.message); });
}

export function disconnected() { link = have = null; picked.clear(); msg(''); render(); }

for (const id of ['all', 'in', 'up', 'out']) $('f-' + id).addEventListener('click', () => { show = id; render(); });
$('a-search').addEventListener('input', e => { search = e.target.value; render(); });
$('a-apply').addEventListener('click', apply);
$('a-clear').addEventListener('click', () => { picked.clear(); render(); });
$('a-all').addEventListener('click', () => { for (const x of shelf(version, have)) if (x.state === 'update') picked.set(x.id, 'add'); render(); apply(); });
$('a-version').addEventListener('change', e => { version = market.versions.find(v => v.sha === e.target.value); picked.clear(); render(); });
$('a-sysver').addEventListener('change', () => { own = null; $('a-file').value = ''; render(); });
$('a-sys').addEventListener('click', updateSystem);
$('a-file').addEventListener('change', async e => { const f = e.target.files[0]; own = f ? new Uint8Array(await f.arrayBuffer()) : null; render(); });
