// Apps from other repositories, on the Apps tab of remote.html: paste a GitHub link, see its apps, install them, keep them in step.
// lib/repos.js reads the repositories, lib/ownbuild.js builds, apps.js sends. docs/MAKE-APPS.md.
import { parseRepo, repoName, repoUrl, sameRepo, fetchRepo, stateOf } from './lib/repos.js';
import { buildAll, versionHas } from './lib/ownbuild.js';
import { APPS, appPicture, appAuthor } from './lib/appinfo.js';
import { OURS, RF_WARN } from './lib/ours.js';
import { rfOf, warnOf } from './lib/userapp.js';
import { verText } from './lib/patch.js';
import { installOwn, removeOwn, radioApps, radioHave, ourNames, marketVersion, chooseNewer, setOthers, setRepoApps, chosenSource, chooseSource } from './apps.js';

const $ = id => document.getElementById(id);
const STORE = 'uv5r-repos';                         // [{repo, sha, date, at, apps, skipped, error}]
const SITE = () => [...APPS.filter(a => !a.moved).map(a => a.name), ...ourNames()];
let busy = false;

const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text != null) e.textContent = text; return e; };
const button = (text, cls, fn) => { const b = el('button', cls, text); b.type = 'button'; b.disabled = busy; b.onclick = fn; return b; };
const load = () => { try { const l = JSON.parse(localStorage.getItem(STORE) || '[]'); return Array.isArray(l) ? l.filter(s => !sameRepo(s.repo, OURS)) : []; } catch { return []; } };
let list = load();
function save() { try { localStorage.setItem(STORE, JSON.stringify(list)); return true; } catch { return false; } }
function msg(t, kind = '') { const m = $('sr-msg'); m.textContent = t; m.className = 'msg ' + kind; }
function log(t) { const l = $('alog'); l.textContent += t + '\n'; l.scrollTop = l.scrollHeight; }

async function run(fn) {
  if (busy) return;
  busy = true; render();
  try { await fn(); } catch (e) { msg('Not done: ' + e.message, 'bad'); log('Not done: ' + e.message); }
  busy = false; $('sr-bar').hidden = true; render();
  document.dispatchEvent(new Event('repos-changed'));
}

// --- the repositories
async function sync(s) {
  s.tried = Date.now();
  try {
    const r = await fetchRepo(s.repo, undefined, s.apps ? [s.sha] : []);    // nothing new: one request
    if (!r.same) Object.assign(s, r);
    Object.assign(s, { at: Date.now(), error: '' });
  } catch (e) { s.error = e.message; throw e; }
}
// looking at a link: -> the repository with its apps, not added yet
async function look(text) {
  const repo = parseRepo(text);
  if (sameRepo(repo, OURS)) throw new Error('those apps are on the Apps page already');
  const old = list.find(x => sameRepo(x.repo, repo));
  if (old) return { old };
  if (list.length >= 20) throw new Error('20 repositories at most');
  const s = { repo };
  await sync(s);
  if (!s.apps.length) throw new Error('no apps there: an app is a .c file with a USER_APP line');
  return { s };
}
const changed = () => document.dispatchEvent(new Event('repos-changed'));
function keepIt(s) {
  list.push(s);
  msg(`${s.apps.length} app${s.apps.length > 1 ? 's' : ''} in ${repoName(s.repo)}.` + (save() ? '' : ' This browser has no room to remember it.'), 'good');
}
const add = text => run(async () => {
  msg('Looking…');
  const { s, old } = await look(text);
  if (old) throw new Error('that one is here already');
  keepIt(s);
  $('sr-link').value = '';
});
// By itself: when the page opens, when it comes back into view, on the pages that show these apps, and while it stays open.
// GitHub allows 60 requests an hour, so more repositories are looked at less often.
let syncing = false;
async function autoSync() {
  if (syncing || busy || document.hidden) return;
  const every = Math.max(10, list.length * 2) * 60e3;
  const stale = list.filter(s => !(Math.max(s.at || 0, s.tried || 0) > Date.now() - every));
  if (!stale.length) return;
  syncing = true;
  const shown = () => JSON.stringify(list.map(s => [s.sha, s.error])), was = shown();
  for (const s of stale) try { await sync(s); } catch { /* said under its name; the next round tries again */ }
  syncing = false;
  save();
  if (!busy) render();
  if (shown() !== was) changed();
}
function drop(s) {
  if (!confirm(`Take ${repoName(s.repo)} off this page? Its apps stay in the radio.`)) return;
  list = list.filter(x => x !== s);
  save(); msg(''); render();
  document.dispatchEvent(new Event('repos-changed'));
}

// --- the apps
// One card for each name. A name one of the site's apps has gets none here: its card on the Apps page offers the source.
// A name two repositories have gets one card, with the same choice.
const found = name => list.flatMap(s => (s.apps || []).filter(a => a.name === name).slice(0, 1).map(a => ({ s, a })));
setOthers(name => found(name).map(({ s, a }) => ({ key: repoUrl(s.repo), label: repoName(s.repo), app: a,
  warn: [warnOf(a.code), rfOf(a.code) && RF_WARN].filter(Boolean).join(' ') })));
setRepoApps(() => {
  const site = SITE();
  return [...new Set(list.flatMap(s => (s.apps || []).map(a => a.name)))].filter(n => !site.includes(n))
    .map(name => ({ name, all: found(name).map(({ s, a }) => ({ key: repoUrl(s.repo), owner: s.repo.owner, label: repoName(s.repo), app: a })) }));
});
function rows() {
  const site = SITE(), out = [];
  for (const name of new Set(list.flatMap(s => (s.apps || []).map(a => a.name)))) {
    if (site.includes(name)) continue;
    const all = found(name), x = all.find(y => repoUrl(y.s.repo) === chosenSource(name)) || all[0];
    out.push({ ...x, all, ...stateOf(x.a, radioApps(), []) });
  }
  return out;
}
const updates = () => rows().filter(x => x.state === 'update');

const install = what => run(async () => {
  if (!$('sr-ok').checked) { msg('Tick the box first.', 'bad'); location.hash = '#radio/sources'; $('sr-ok').scrollIntoView({ block: 'center' }); return; }
  const have = radioHave();
  if (!have) throw new Error('connect a radio first');
  msg('Building. First time: 21 MB download.');
  const made = await buildAll(what.map(x => x.a.code), marketVersion(), have, log, SITE()).catch(async e => {
    if (!e.needs) throw e;
    const name = await chooseNewer(sha => versionHas(sha, e.needs)).catch(() => '');
    throw new Error(e.message + (name ? `. It needs ${name}, chosen above: press "Update all" there, then install again`
      : '. Update the radio first.'));
  });
  msg('Press MENU on the radio to go ahead.');
  const bar = $('sr-bar');
  await installOwn(made, msg, (a, b) => { bar.hidden = false; bar.max = b; bar.value = a; });
});
const remove = x => run(async () => {
  msg(`Press MENU on the radio to delete ${x.a.name}.`);
  await removeOwn(x.mod, msg);
});

function card(x) {
  const c = el('article', 'app-card'), b = el('div', 'app-body'), head = el('div', 'app-head');
  head.append(el('h3', null, x.a.name));
  if (x.state === 'installed' || x.state === 'update') head.append(el('span', 'badge ' + x.state, x.state === 'update' ? 'Update' : 'Installed'));
  const warn = [warnOf(x.a.code), rfOf(x.a.code) && RF_WARN].filter(Boolean).join(' ');
  b.append(head, ...(warn ? [el('p', 'app-warn', warn)] : []), el('p', 'app-text', x.a.about.charAt(0).toUpperCase() + x.a.about.slice(1)));
  const bits = [x.state === 'update' ? `${verText(x.mod.ver)} → ${verText(x.a.ver)}` : 'version ' + verText(x.a.ver), ...(x.a.path ? [x.a.path] : [])];
  const meta = el('p', 'app-meta', bits.join(' · '));
  meta.append(...appAuthor(x.a.author));
  b.append(meta);
  if (x.all.length > 1) {                  // whose
    const l = el('label', 'app-source', 'Source '), sel = el('select');
    for (const y of x.all) { const o = el('option', null, repoName(y.s.repo)); o.value = repoUrl(y.s.repo); sel.append(o); }
    sel.value = repoUrl(x.s.repo); sel.disabled = busy;
    sel.onchange = () => { chooseSource(x.a.name, sel.value); render(); };
    l.append(sel); b.append(l);
  }
  const acts = el('div', 'app-acts');
  const put = (t, cls, fn) => { const e = button(t, cls, fn); if (!radioApps()) { e.disabled = true; e.title = 'Connect a radio first'; } e.setAttribute('aria-label', `${t} ${x.a.name}`); acts.append(e); };
  if (x.state === 'available') put('Install', 'primary', () => install([x]));
  if (x.state === 'update') put('Update', 'primary', () => install([x]));
  if (x.mod) put('Delete', '', () => remove(x));
  const look = button('Look at the code', '', () => { document.dispatchEvent(new CustomEvent('own-code', { detail: x.a.code })); });
  look.setAttribute('aria-label', `Look at the code of ${x.a.name}`);
  acts.append(look);
  b.append(acts);
  c.append(appPicture({ title: x.a.name, img: null }), b);
  return c;
}

export function render() {
  const all = rows(), box = $('sr-list');
  box.textContent = '';
  for (const s of list) {
    const h = el('div', 'src-head'), a = el('a', null, repoName(s.repo));
    a.href = repoUrl(s.repo); a.target = '_blank'; a.rel = 'noopener noreferrer';
    h.append(a, el('span', 'small', s.at ? `${s.date}, ${s.sha.slice(0, 7)}. Looked at ${new Date(s.at).toLocaleString()}.` : ''), button('Remove', '', () => drop(s)));
    box.append(h);
    if (s.error) box.append(el('p', 'msg bad', s.error));
    const g = el('div', 'app-grid');
    g.append(...all.filter(x => x.s === s).map(card));
    box.append(g);
    const ours = (s.apps || []).filter(a => SITE().includes(a.name)).map(a => a.name);
    if (ours.length) box.append(el('p', 'small', `Also one of ours, so it has no card here: ${ours.join(', ')}. Choose the source on its card on the Apps page.`));
    if (s.skipped?.length) box.append(el('p', 'small', 'Left out: ' + s.skipped.map(k => `${k.path} (${k.why})`).join(', ') + '.'));
  }
  const up = updates();
  $('sr-add').disabled = busy;
  $('sr-up').hidden = !up.length || !radioApps();
  $('sr-up').disabled = busy;
  $('sr-up').textContent = `Update (${up.length})`;
  $('sr-note').hidden = !list.length;
}

$('sr-form').addEventListener('submit', e => { e.preventDefault(); if ($('sr-link').value.trim()) add($('sr-link').value); });
$('sr-up').addEventListener('click', () => install(updates()));
document.addEventListener('our-apps', render);
document.addEventListener('source-chosen', render);

// --- the README button: remote.html?add=owner/repo asks in a window of its own
const sheet = $('add-sheet');
async function addFromLink(text) {
  const body = $('add-body'), title = el('h3', null, 'Add app repository'), note = el('p', 'msg', 'Looking…');
  const acts = el('div', 'app-acts');
  const see = () => { sheet.close(); location.hash = '#apps'; };
  body.replaceChildren(title, note);
  $('add-close').textContent = 'Cancel';
  sheet.showModal();
  let found;
  try { found = await look(text); } catch (e) { note.textContent = 'Not added: ' + e.message + '.'; note.className = 'msg bad'; $('add-close').textContent = 'Close'; return; }
  if (!sheet.open) return;
  if (found.old) {
    note.textContent = `${repoName(found.old.repo)} is added already.`;
    acts.append(button('See its apps', 'primary', see));
    body.append(acts);
    $('add-close').textContent = 'Close';
    return;
  }
  const s = found.s, a = el('a', null, repoName(s.repo)), ul = el('ul', 'add-apps');
  a.href = repoUrl(s.repo); a.target = '_blank'; a.rel = 'noopener noreferrer';
  note.replaceChildren(a); note.className = '';
  for (const x of s.apps) {
    const li = el('li'), warn = [warnOf(x.code), rfOf(x.code) && RF_WARN].filter(Boolean).join(' ');
    li.append(el('b', null, x.name), el('span', null, x.about.charAt(0).toUpperCase() + x.about.slice(1)));
    if (warn) li.append(el('span', 'app-warn', warn));
    ul.append(li);
  }
  const ack = el('label', 'ack'), box = el('input'), yes = button('Add', 'primary', () => {
    if (!list.some(x => sameRepo(x.repo, s.repo))) keepIt(s);
    $('sr-ok').checked = true;                 // said here, so not asked again
    render(); changed(); see();
  });
  box.type = 'checkbox'; yes.disabled = true;
  box.onchange = () => { yes.disabled = !box.checked; };
  ack.append(box, ' I understand');
  acts.append(yes);
  body.append(ul, el('p', 'app-warn', 'An app from someone else can hang the radio, change its memory or transmit. Install only code you trust.'), ack, acts);
}
$('add-close').addEventListener('click', () => sheet.close());

const want = new URLSearchParams(location.search).get('add');
if (want) {
  const here = new URL(location.href);
  here.searchParams.delete('add');             // a reload does not ask again
  here.hash = '#apps';
  history.replaceState(null, '', here);
  addFromLink(want.slice(0, 200));
}
render();
autoSync();
document.addEventListener('visibilitychange', autoSync);
addEventListener('hashchange', autoSync);
setInterval(autoSync, 60e3);
