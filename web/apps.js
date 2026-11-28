// The "Apps and updates" part of remote.html: what is in the connected radio, what a version has, install, update and
// remove. remote.js owns the link and calls connected() and disconnected(). See docs/PATCH-UPDATE.md.
import { buildFirmware } from './lib/build.js';
import { loadIndex, loadVersion, buildName } from './lib/versions.js';
import { remember, recall } from './lib/buildcache.js';
import { radioInfo, askRadio, waitMenu, radioState, bye, compare, install, remove, commitOf } from './lib/updater.js';

const $ = id => document.getElementById(id);
const BASE = new URL('.', import.meta.url).href;
const DAY = 24 * 3600 * 1000;
let link = null, have = null, index = null, target = null, built = null, own = null, old = null, busy = false;
let closing = () => {};
export const updating = () => busy;

function msg(t, kind = '') { $('amsg').textContent = t; $('amsg').className = 'msg ' + kind; }
function log(t) { const l = $('alog'); l.textContent += t + '\n'; l.scrollTop = l.scrollHeight; }
function bar(a, b) { $('abar').hidden = false; $('abar').max = b; $('abar').value = a; }
const split = v => 'src/module/map.h' in v.files;

// --- versions
async function versions() {
  if (index) return;
  try { index = await loadIndex(BASE); } catch { msg('This copy of the site has no versions. Choose a firmware.bin instead.'); return; }
  const sel = $('a-version'), add = (sha, text) => { const o = document.createElement('option'); o.value = sha; o.textContent = text; sel.append(o); };
  for (const r of index.releases) add(r.sha, `${r.tag} (${r.date})`);
  for (const c of index.commits) if (!index.releases.some(r => r.sha === c.sha)) add(c.sha, `${c.sha.slice(0, 7)} (${c.date}) ${c.subject.slice(0, 50)}`);
  sel.value = await newest();
}

// the newest release that can go on in parts, else the newest commit on the site
async function newest() {
  for (const r of index.releases.slice(0, 1)) {
    try { if (split(await loadVersion(BASE, index, r.sha))) return r.sha; } catch { /* */ }
  }
  return index.head;
}

// --- what is where
function rows() {
  const t = $('a-rows');
  t.textContent = '';
  if (!have) return;
  let c = null;
  try { c = built && compare(have, built); } catch (e) { msg(e.message, 'bad'); }
  const list = have.mods.map(m => ({ name: m.name, mod: m, now: c?.mods.find(x => x.id === m.id) }));
  if (c) for (const m of c.absent) list.push({ name: m.name, mod: null, now: m });
  for (const r of list) {
    const tr = document.createElement('tr'), td = x => { const d = document.createElement('td'); d.append(x); tr.append(d); };
    const same = r.mod && r.now && r.mod.crc === r.now.crc;
    td(r.name);
    td(r.mod ? (r.mod.size / 1024).toFixed(1) + ' KB' : 'not in the radio');
    td(!c ? 'not checked yet' : !r.now ? 'not in this version' : same ? 'same' : r.mod ? 'different' : 'can be added');
    const acts = document.createElement('span');
    const button = (text, fn) => { const b = document.createElement('button'); b.type = 'button'; b.textContent = text; b.disabled = busy; b.onclick = fn; acts.append(b, ' '); };
    if (r.now && !same) button(r.mod ? 'Update' : 'Install', () => job(false, [r.now]));
    if (r.mod) button('Remove', () => removeApp(r.mod));
    td(acts);
    t.append(tr);
  }
  const used = have.mods.reduce((a, m) => a + Math.ceil(m.size / 4096), 0);
  $('a-space').textContent = `${have.mods.length} apps in the radio, ${used * 4} of 100 KB. System: ${have.build}.` +
    (c ? (c.system ? ' The chosen version has a different system.' : ' The system is the same as the chosen version.') : '');
  $('a-all').disabled = busy || !c || !(c.system || c.changed.length);
  $('a-check').disabled = busy || !(own || $('a-version').value);
}

async function ensureBuilt() {
  if (built) return;
  if (own) { built = own; return; }
  const v = await loadVersion(BASE, index, $('a-version').value, log);
  if (!split(v)) throw new Error('that version is from before apps could be updated one by one');
  old = await recall(have.sum);            // the switches this radio's system was built with, if it was built here
  const sw = { ...(old?.switches || {}) };
  for (const k of Object.keys(sw)) if (!v.features.some(f => f.name === k)) delete sw[k];
  msg('Building ' + buildName(index, v) + ' in this browser. The first time takes a minute or two.');
  const r = await buildFirmware(BASE, v, sw, buildName(index, v), log);
  built = r.bin;
  target = v;
  await remember(built, sw, v.sha);
}

// one thing at a time, with the buttons off and the page's other polling stopped
async function run(fn) {
  if (busy || !link) return;
  busy = true; rows();
  try { await fn(); } catch (e) { msg(e.message, 'bad'); log(e.message); }
  busy = false; $('abar').hidden = true; rows();
}

const check = () => run(async () => {
  await ensureBuilt();
  const c = compare(have, built);
  msg(c.system || c.changed.length ? 'There is something to update.' : 'The radio has everything in this version.', 'good');
});

async function menu(system, n, label) {
  await askRadio(link, system, n, label);
  msg('Press MENU on the radio to install.');
  const r = await waitMenu(link, () => !!link);
  if (r !== 'go') { await bye(link); throw new Error(r === 'no' ? 'Later was chosen on the radio. Nothing changed.' : 'Nobody pressed MENU on the radio. Nothing changed.'); }
}

async function send(c, system, mods) {
  msg('Installing. Leave the radio on and the link open.');
  old = old || await recall(have.sum);
  await install(link, have, c, { system, mods, old: old?.sys, log, progress: bar });
  msg('Sent. The radio is restarting' + (system ? ' and puts the new system in, which takes up to a minute. Don\'t turn it off.' : '.')
    + ' Connect again after that.', 'good');
  setTimeout(() => closing(), 1500);
}

function job(system, mods) {
  return run(async () => {
    await ensureBuilt();
    const c = compare(have, built);
    await menu(system, mods.length, mods.length === 1 && !system ? mods[0].name : c.head.build.slice(0, 20));
    await send(c, system, mods);
  });
}

const removeApp = m => run(async () => {
  await menu(false, 1, 'REMOVE ' + m.name);
  await remove(link, m);
  msg(m.name + ' is out. The radio is restarting; connect again after that.', 'good');
  setTimeout(() => closing(), 1500);
});

// --- the radio's own "update available" screen: shown when the site has something newer than what it runs
async function offer() {
  if (!index || have.kind !== 1) return;
  const here = commitOf(index, have.build), sha = $('a-version').value, then = index.commits.find(c => c.sha === sha);
  if (!here || !then || here.sha === then.sha || here.time >= then.time) {
    msg(here && then ? 'The radio runs the newest version.' : 'Connected. The site does not know this radio\'s build, so check below.');
    return;
  }
  const v = await loadVersion(BASE, index, sha);
  if (!split(v)) { msg('Connected.'); return; }
  const name = buildName(index, v).replace(/-web$/, '');
  let later = {};
  try { later = JSON.parse(localStorage.getItem('uv5r-later') || '{}'); } catch { /* */ }
  if (later[name] && Date.now() - later[name] < DAY) { msg(`Version ${name} is out. You chose later on the radio today.`); return; }
  msg(`Version ${name} is out. The radio is asking too: press MENU on it, or use the buttons here.`);
  await askRadio(link, true, 0, name);
  const l = link, r = await waitMenu(l, () => link === l && !busy, 90000);
  if (r === 'no') { try { localStorage.setItem('uv5r-later', JSON.stringify({ [name]: Date.now() })); } catch { /* */ } msg('Later was chosen on the radio.'); }
  if (link !== l || busy) return;
  if (r !== 'go') { await bye(l); return; }
  await run(async () => {
    const alive = setInterval(() => radioState(l).catch(() => {}), 10000);   // the radio's screen stays open during the build
    try { await ensureBuilt(); } finally { clearInterval(alive); }
    const c = compare(have, built);
    await send(c, c.system, c.changed);
  });
}

export async function connected(l, close) {
  link = l; closing = close; have = built = old = null;
  $('a-panel').hidden = false;
  try { have = await radioInfo(l); } catch (e) {
    msg('This radio\'s firmware cannot be updated in parts yet. Put a current build on with the cable once (Build and flash), then come back here.');
    return;
  }
  if (have.kind !== 1) msg('This is an NRFB radio. The site builds for NRF only, so choose an NRFB firmware.bin you built yourself.');
  await versions();
  old = await recall(have.sum);
  rows();
  offer().catch(e => { if (link === l) msg(e.message); });
}

export function disconnected() { link = have = null; rows(); $('a-check').disabled = $('a-all').disabled = true; }

$('a-check').addEventListener('click', check);
$('a-all').addEventListener('click', () => { const c = compare(have, built); job(c.system, c.changed); });
$('a-version').addEventListener('change', () => { built = own = null; $('a-file').value = ''; rows(); });
$('a-file').addEventListener('change', async e => {
  const f = e.target.files[0];
  own = f ? new Uint8Array(await f.arrayBuffer()) : null;
  built = null;
  if (have && own) check();
});
