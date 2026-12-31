// The page: pick the radio and files, the switches, build, check, flash. See docs/WEB-FLASHER.md.
import { NAMES, EXPERIMENTAL, pageDefault, isApp, firstSentence, renderSwitches } from './lib/switches.js';
import { t, radioLanguage } from './lib/i18n.js';
import { revealDetails } from './lib/flash-layout.js';
import { KINDS, sha256, prepareImage, needsRescueWarning, RESCUE_WARNING, ufwcheck, applyPatch, checkImage } from './lib/ufw.js';
import { PROG_BAUD, writePicture, readPicture, pictureFrom, drawRgb565, BLANK_PICTURE } from './lib/radio.js';
import { buildFirmware, prefetchToolchain } from './lib/build.js';
import { countInstall } from './lib/installs.js';
import { fetchStock, fetchPatch, SOURCES } from './lib/fetchstock.js';
import { loadIndex, loadVersion, defaultSha, buildName } from './lib/versions.js';
import { cfgCode } from './lib/cfg.js';
import { remember } from './lib/buildcache.js';
import { roomOfVersion, appBySwitch, appPicture, appText, modulesOfVersion } from './lib/appinfo.js';
import { working } from './lib/working.js';
import { buttonBar } from './lib/buttonbar.js';
import { flashRadio, WebSerialLink, APP_BAUD } from './lib/flasher.js';
import { makeRecovery } from './lib/recovery.js';

const $ = id => document.getElementById(id);
const BASE = new URL('.', import.meta.url).href;
const state = { variant: null, stock: null, patch: null, bin: null, img: null, checks: null, building: false,
  flashing: false, cancel: false, trace: [], source: 'build', own: null, ownName: '', appCheck: null };
let meta, index, version = null, feats = [];   // feats: this version's switches (features.mk)

function msg(el, text, kind = '') { el.textContent = text; el.className = 'msg ' + kind; }
function logTo(el) { return s => { el.textContent += s + '\n'; el.scrollTop = el.scrollHeight; }; }
function download(bytes, name, type = 'application/octet-stream') {
  const a = document.createElement('a');
  a.href = URL.createObjectURL(new Blob([bytes], { type }));
  a.download = name; a.click();
  setTimeout(() => URL.revokeObjectURL(a.href), 5000);
}

// --- 1. radio and files
// Browsers put back ticks from the last visit without telling the page. The radio kind and the risk ticks must be
// chosen on each visit (never NRF by accident, AGENTS rule 4), so clear them all.
for (const e of document.querySelectorAll('input[name=hw], input[name=fwv], input[name=rkind], #ack, #confirm')) e.checked = false;
// The flasher can't read a radio's hardware version, so the person says it before Flash turns on. A radio that is not
// V1.7 may be flashed, after being told that the stock file is V1.7's and the PTT buttons are swapped (issue 62).
const hwOk = () => !!document.querySelector('input[name=hw]:checked');
document.querySelectorAll('input[name=hw]').forEach(r => r.addEventListener('change', async () => {
  // a version from before the switch cannot swap the buttons: take the newest one, as for NRFB below
  if (r.value === 'other' && version && !feats.some(f => f.name === SWAP) && index.head !== version.sha) {
    movedFrom = index.releases.find(x => x.sha === version.sha)?.tag || version.sha.slice(0, 7);
    await pickVersion(index.head);
  }
  applyHw();
  askFirmware();
  refresh();
}));
// Step 1 asks one thing at a time: hardware, then firmware version, then NRF or NRFB. Changing an answer takes back
// the ones after it, so the kind is always chosen on purpose.
const picked = name => document.querySelector(`input[name=${name}]:checked`)?.value;
const untick = name => { for (const e of document.querySelectorAll(`input[name=${name}]`)) e.checked = false; };
function askFirmware() {
  const hw = picked('hw');
  $('q-fw').hidden = false;
  $('o-fw26').hidden = hw === '17';
  // V1.0 radios have been seen with V0.26 and V0.27
  for (const v of ['04', '05']) $('o-fw' + v).hidden = hw === 'other';
  untick('fwv'); untick('rkind');
  $('q-kind').hidden = true;
  clearVariant();
}
document.querySelectorAll('input[name=fwv]').forEach(r => r.addEventListener('change', () => {
  untick('rkind');
  $('q-kind').hidden = false;
  clearVariant();
}));
document.querySelectorAll('input[name=rkind]').forEach(r => r.addEventListener('change', () => {
  const fw = picked('fwv'), nrf = r.value === 'nrf';
  if (nrf === (fw === '27' || fw === '26')) setVariant(nrf ? (fw === '26' ? 'nrfhw10' : 'nrf') : fw === '05' ? 'nrfb05' : 'nrfb');
  else {
    clearVariant();
    msg($('variant-msg'), t`V0.${fw} and ${nrf ? 'NRF' : 'NRFB'} don't go together. Check both on the radio before going on.`, 'bad');
  }
}));
const SWAP = 'ENABLE_SWAP_PTT';
let movedFrom = '';   // the version left for one that has the switch
// V1.0 turns the PTT swap on and V1.7 turns it off. A radio already on ours keeps the person's own setting.
function applyHw() {
  const hw = document.querySelector('input[name=hw]:checked')?.value, box = $('ft-' + SWAP);
  // a V1.0 radio's update mode is on the other button: the core, which looks for it, never swaps
  for (const e of document.querySelectorAll('.upd-key')) e.textContent = hw === 'other' ? t('PTT-B') : t('PTT-A');
  if (box && (hw === '17' || hw === 'other') && box.checked !== (hw === 'other')) {
    box.checked = hw === 'other';
    saveFeatures(); state.bin = null; state.img = null; state.checks = null; showChecks(); featureHints();
  }
  msg($('hw-msg'), hw !== 'other' ? '' : t('Hardware V1.0 is experimental: we have no V1.0 radio to test on, so you flash at your own risk. Keep a flash dump if you can. Update mode on these radios is PTT-B + =.') + ' '
    + (box ? '' : t('This version cannot swap PTT-A and PTT-B; pick a newer one.') + ' ')
    + (movedFrom ? t`The newest version is picked, because ${movedFrom} cannot swap them.` : ''), 'warn');
}
// nothing of one kind may be left over for the other: files, build and ticks all start again
function dropKind(v) {
  Object.assign(state, { variant: v, stock: null, patch: null, bin: null, img: null, checks: null, own: null, ownName: '', appCheck: null });
  for (const id of ['f-stock', 'f-patch', 'f-own']) $(id).value = '';
  for (const id of ['m-stock', 'm-patch', 'm-own', 'src-msg']) msg($(id), '');
  $('ack').checked = $('confirm').checked = false;
}
function clearVariant() {
  msg($('variant-msg'), '');
  if (!state.variant) return;
  dropKind(null);
  $('files').hidden = true;
  $('nrfb-risk').hidden = true;
  showChecks(); refresh();
}
function setVariant(v) {
  if (state.variant !== v) dropKind(v);
  const k = kind();
  msg($('variant-msg'), { nrf: t('NRF (V0.27): the kind our firmware runs on. Many people have flashed it successfully, but we cannot guarantee it will work perfectly the first time.'),
    nrfb: t('NRFB (V0.04): our firmware has been run on this kind by a few people. Only for a radio that shipped with V0.04: a V0.05 radio would not start. We cannot guarantee it will work perfectly the first time.'),
    nrfb05: t('NRFB (V0.05): several people have flashed a V0.05 radio successfully, but some radios failed. We cannot guarantee it will work perfectly the first time.'),
    nrfhw10: t('NRF (V0.26, hardware V1.0): people report successful flashes of V0.26 radios, but we cannot guarantee it will work perfectly the first time.') }[v],
    v === 'nrf' ? 'good' : 'warn');
  const v10 = picked('hw') === 'other';   // a V1.0 radio gets its own words, not V1.7's
  if (v10) msg($('variant-msg'), k.v026
    ? t('V1.0 with V0.26: people report successful flashes, but we have not tried it ourselves and cannot guarantee it will work perfectly the first time. It uses the V0.26 file, and PTT-A and PTT-B are swapped. Going back to stock writes a V0.26 file we assembled from another radio\'s flash dump. If what you flash does not start, the cable may not bring the radio back: you would have to open it and use USB rescue mode.')
    : t('V1.0 with V0.27: others report that it flashes; we have not tried it. Swap PTT-A and PTT-B is ticked under Features: an owner reported that this puts the buttons right (issue 62). Going back to stock writes a V0.27 file made for V1.7, which is expected to leave A and B reversed.'), 'warn');
  $('files').hidden = false;
  $('nrfb-risk').hidden = k.label === 'NRF';
  const stockKind = k.v026 ? t`A ${k.stockName} update file we assembled from a flash dump` : t`Baofeng's ${k.stockName} update file`;
  const stockWhere = SOURCES[v].stock ? t('(an unofficial copy on MEGA).') : t('(your own copy: load it below).');
  $('stock-text').textContent = `${stockKind} ${stockWhere}`;
  $('n-stock').textContent = k.stockFile;
  $('n-patch').textContent = SOURCES[v].patch;
  const stockBack = k.v026 ? t`back to stock ${k.stockName}` : t`back to Baofeng's ${k.stockName}`;
  $('stock-sub').textContent = stockBack
    + (picked('hw') !== 'other' ? '' : k.v026 ? t(': assembled by us, untried') : t(': the V1.7 file, A and B will likely be reversed'));
  fetchBoth();
  if (version && !buildsKind(version)) {       // and back again for the other kind
    state.before = version.sha;
    msg($('variant-msg'), $('variant-msg').textContent + ' ' + t('The version you had can\'t be built for it, so the newest one is picked below.'), 'warn');
    pickVersion(index.head);
  } else if (state.before && v === 'nrf') { pickVersion(state.before); state.before = null; }
  showChecks(); refresh();
}
const kind = () => KINDS[state.variant];
const buildsKind = v => kind()?.goal !== 'nrfb' || /^nrfb:/m.test(v.files.Makefile);   // the Makefile's nrfb target

// both outside files, fetched by this browser from where the README links them, then checked like loaded ones
async function fetchBoth() {
  const v = state.variant, still = () => state.variant === v;   // the other kind may be picked meanwhile
  $('b-fetch').disabled = true;
  state.fetching = true;
  const jobs = [];
  if (!state.stock && !SOURCES[v].stock) msg($('m-stock'), t`Load your own ${KINDS[v].stockFile} below.`, 'warn');
  else if (!state.stock) jobs.push((async () => {
    msg($('m-stock'), t('Downloading from MEGA...'));
    try {
      const b = await fetchStock(v, (g, total) => still() && msg($('m-stock'), t`Downloading from MEGA... ${Math.floor(100 * g / (total || g))} %`));
      if (still()) await setStock(b);
    } catch (e) { if (still()) msg($('m-stock'), t`Could not fetch it: ${e.message}. Load the file by hand below.`, 'bad'); }
  })());
  if (!state.patch) jobs.push((async () => {
    msg($('m-patch'), t('Downloading...'));
    try { const p = await fetchPatch(v, BASE); if (still()) setPatch(p); } catch (e) { if (still()) msg($('m-patch'), t`Could not fetch it: ${e.message}. Load the file by hand below.`, 'bad'); }
  })());
  await Promise.all(jobs);
  if (still()) state.fetching = false;
  $('b-fetch').disabled = false;
  await combine();
  if (still() && !(state.stock && state.patch)) $('files-fold').open = true;   // something to do by hand
  refresh();
}
$('b-fetch').addEventListener('click', () => { state.stock = null; state.patch = null; state.img = null; fetchBoth(); });

$('f-stock').addEventListener('change', async e => {
  state.stock = null; state.img = null;
  const f = e.target.files[0]; if (!f) return refresh();
  await setStock(new Uint8Array(await f.arrayBuffer()));
  await combine(); refresh();
});
async function setStock(b) {
  const s = await sha256(b);
  const k = kind(), o = Object.values(KINDS).find(x => x !== k && x.stockSha === s);
  if (s === k.stockSha) { state.stock = b; msg($('m-stock'), t`ok: ${k.stockFile} (SHA-256 matches)`, 'good'); }
  else if (o) msg($('m-stock'), t`This is the stock file for ${o.label} ${o.stockName} radios. You picked ${k.label} ${k.stockName}.`, 'bad');
  else msg($('m-stock'), t`Not ${k.stockFile} (SHA-256 ${s.slice(0, 16)}…). Use the unchanged stock file.`, 'bad');
}

$('f-patch').addEventListener('change', async e => {
  state.patch = null; state.img = null;
  const f = e.target.files[0]; if (!f) return refresh();
  try { setPatch(JSON.parse(await f.text())); } catch (err) { msg($('m-patch'), err.message, 'bad'); }
  await combine(); refresh();
});
function setPatch(p) {
  try {
    if (p.name !== 'baofeng-uv5rmini-firmware' || p.format !== 1) throw new Error(t('not a baofeng-uv5rmini-firmware patch'));
    const k = kind();
    if (p.base !== k.base) throw new Error(t`this patch is for base ${p.base}, not ${k.base}`);
    // V0.26 takes the V0.27 patch (lib/ufw.js applyPatch)
    if (p.stock?.['.ufw']?.sha256 !== (k.v026 ? KINDS.nrf : k).stockSha) throw new Error(t`this patch is not made from ${k.stockFile}`);
    state.patch = p;
    msg($("m-patch"), t`ok: ${p.build?.name || p.version || t('patch')} (adds the loader to ${k.base})`, "good");
  } catch (err) {
    msg($('m-patch'), err.message, 'bad');
  }
}

// --- 2. version and features
function short(c) { return c.sha.slice(0, 7); }
function trim(s, n) { return s.length > n ? s.slice(0, n - 1) + '…' : s; }
function renderVersions(selected) {
  const sel = $('ver'); sel.textContent = '';
  const group = (label, rows) => {
    if (!rows.length) return;
    const g = document.createElement('optgroup'); g.label = label;
    for (const [value, text] of rows) g.append(new Option(text, value));
    sel.append(g);
  };
  const bySha = Object.fromEntries(index.commits.map(c => [c.sha, c]));
  group(t('Releases'), index.releases.map(r => [r.sha, `${r.tag} · ${r.date}`]));
  group(t('Branches'), index.branches.map(b => index.commits.find(c => (c.tips || []).includes(b)))
    .filter(Boolean).map(c => [c.sha, `${c.tips.join(', ')} · ${short(c)} · ${c.date}`]));
  group(t('Recent commits'), index.commits.map(c => [c.sha, `${short(c)} · ${c.date} · ${trim(c.subject, 60)}`]));
  if (selected && !bySha[selected]) group(t('From GitHub'), [[selected, `${selected.slice(0, 7)} · ${version ? version.date + ' · ' + trim(version.subject, 60) : ''}`]]);
  sel.value = selected || '';
}
async function pickVersion(ref) {
  msg($('ver-msg'), t`Loading ${ref.slice(0, 40)}...`);
  $('st-ver').textContent = t('loading'); $('st-ver').className = 'v';
  try {
    const v = await loadVersion(BASE, index, ref, s => msg($('ver-msg'), s));
    version = v; feats = v.features;
    try { localStorage.setItem('uv5r-version', defaultSha(index) + ' ' + v.sha); } catch { /* private window */ }
    renderVersions(v.sha);
    const rel = index.releases.find(r => r.sha === v.sha);
    const tips = (index.commits.find(c => c.sha === v.sha)?.tips || []);
    msg($('ver-msg'), [rel ? t`Release ${rel.tag}` : tips.length ? t`Newest on ${tips.join(', ')}` : t('Commit'),
      v.sha.slice(0, 10), v.date, v.subject].filter(Boolean).join(' · ') +
      (v.from === 'github' ? ' ' + t('(fetched from GitHub)') : '') + ('src/module/map.h' in v.files ? '. ' + t('Apps can be changed later without flashing.') : '') +
      (feats.length ? '' : '. ' + t('This version has no features.mk: it builds with its Makefile as it is.')), feats.length ? '' : 'warn');
  } catch (e) {
    msg($('ver-msg'), e.message, 'bad');
    if (version) renderVersions(version.sha);
  }
  state.bin = null; state.img = null; state.checks = null;
  renderFeatures(); applyHw(); showChecks(); refresh();
}
$('ver').addEventListener('change', e => pickVersion(e.target.value));
$('ver-form').addEventListener('submit', e => { e.preventDefault(); const r = $('ver-ref').value.trim(); if (r) pickVersion(r); });

const DEPS = {     // shown as hints; the Makefile's own overrides apply in the build (make.js)
  ENABLE_SCREEN_TEST: [['ENABLE_CHIRP', 1]],
  ENABLE_BT_LE: [['ENABLE_APP_FM', 1]],
  ENABLE_APP_BTCHIRP: [['ENABLE_CHIRP', 1], ['ENABLE_BT_LE', 1]],
  ENABLE_BT_PAIRED_ONLY: [['ENABLE_BT_LE', 1]],
  ENABLE_BT_CLASSIC: [['ENABLE_BT_LE', 1]],
  REGION: [['ENABLE_REGIONS', 1]],
};
const STORE = 'uv5r-features-3';   // new key: defaults changed (Bluetooth and paired-only are on), so older saved settings are not reused
// Plain names and groups for the switches; anything new in features.mk lands in "Other" with its own name.
function el(tag, cls, text) { const e = document.createElement(tag); if (cls) e.className = cls; if (text != null) e.textContent = text; return e; }
function cardText(cls, text) { const p = el('p', cls); p.append(...appText(text)); return p; }
function features() {
  const out = {};
  for (const f of feats) {
    const e = $('ft-' + f.name);
    out[f.name] = f.values ? +e.value : (e.checked ? 1 : 0);
  }
  return out;
}
// kept across versions: a switch keeps its setting in every version that has it
// The radio's screen language follows the page's until one is picked here (langChosen).
let langChosen = false;
function saveFeatures() {
  const out = { ...savedFeatures(), ...features() };
  if (langChosen) out.langChosen = 1;
  if (!out.langChosen) delete out.UI_LANGUAGE;
  try { localStorage.setItem(STORE, JSON.stringify(out)); } catch { /* private window */ }
}
function savedFeatures() {
  let s = {};
  try { s = JSON.parse(localStorage.getItem(STORE) || '{}'); } catch { /* private window */ }
  if (!s.langChosen && !s.UI_LANGUAGE) delete s.UI_LANGUAGE;     // English saved by itself, before the page had languages
  return s;
}
// a switch's value on this page before the person changes it
const startValue = f => f.name === 'UI_LANGUAGE' && f.values && radioLanguage() in f.values ? radioLanguage() : pageDefault(f);
function renderFeatures() {
  const saved = savedFeatures();
  const byName = Object.fromEntries(feats.map(f => [f.name, f]));
  renderApps(saved, byName);
  renderSwitches($('features'), feats, f => (f.name in saved ? saved[f.name] : startValue(f)), 'f');
  // the screen language has its own disclosure under Advanced
  $('lang-box').textContent = '';
  const lang = $('fd-UI_LANGUAGE');
  if (lang) $('lang-box').append(lang.closest('.group'));
}
// the apps: cards to pick from, in the order of the Apps page
function renderApps(saved, byName) {
  const box = $('app-picker'); box.textContent = '';
  const mods = version ? modulesOfVersion(version.files) : {};
  const list = feats.filter(isApp).map(f => ({ f, a: appBySwitch(f.name) || { title: NAMES[f.name] || f.name, cat: 'Other', text: t(firstSentence(f.help)), img: null } }));
  for (const cat of ['Tools', 'Listen', 'Digital', 'Games', 'Bluetooth', 'Other']) {
    const rows = list.filter(x => x.a.cat === cat);
    if (!rows.length) continue;
    box.append(el('h3', 'sub-h', t(cat)));
    const g = el('div', 'app-grid');
    for (const { f, a } of rows) {
      const c = el('article', 'app-card'), b = el('div', 'app-body'), head = el('div', 'app-head');
      c.id = 'fd-' + f.name;
      head.append(el('h3', null, a.title));
      if (EXPERIMENTAL.has(f.name)) head.append(el('span', 'exp', t('experimental')));
      const lab = el('label', 'add'), i = el('input');
      i.type = 'checkbox'; i.id = 'ft-' + f.name; i.checked = !!+(f.name in saved ? saved[f.name] : pageDefault(f));
      lab.append(i, document.createTextNode(t('In this build')));
      const acts = el('div', 'app-acts'); acts.append(lab);
      const m = mods[f.name];
      b.append(head, ...(a.warn ? [cardText('app-warn', a.warn)] : []), cardText('app-text', a.text), el('p', 'app-meta', m ? t`takes ${m.kb} KB` : a.builtin ? t('in the system') : ''), el('div', 'needs'), acts);
      c.append(appPicture(a), b);
      g.append(c);
    }
    box.append(g);
  }
  $('apps-h').hidden = !list.length;
}
function appRoom() {
  const f = features(), mods = version ? modulesOfVersion(version.files) : {};
  const on = feats.filter(x => isApp(x) && f[x.name]);
  const n = on.reduce((sum, x) => sum + (mods[x.name]?.kb || 0), 0);
  $('app-room').textContent = !Object.keys(mods).length ? t`${on.length} apps picked. In this version apps can't be changed after flashing.`
    : t`${on.length} apps picked, ${n} of ${roomOfVersion(version.files)} KB of the main flash. More apps are on the Apps page: they go into the external flash later, without flashing again.`;
}
$('app-picker').addEventListener('change', e => {
  const sw = e.target.id.replace(/^ft-/, ''), a = appBySwitch(sw);
  if (a?.bt && e.target.checked) for (const n of ['ENABLE_BT_LE', 'ENABLE_APP_FM']) if ($('ft-' + n)) $('ft-' + n).checked = true;   // they need it
  saveFeatures(); state.bin = null; state.img = null; state.checks = null; showChecks(); refresh();
});
for (const [id, pick] of [['b-apps-all', () => 1], ['b-apps-none', () => 0], ['b-apps-def', f => pageDefault(f)]]) $(id).addEventListener('click', () => {
  for (const f of feats.filter(isApp)) $('ft-' + f.name).checked = !!pick(f);
  if (id === 'b-apps-all' && $('ft-ENABLE_BT_LE')) $('ft-ENABLE_BT_LE').checked = true;
  saveFeatures(); state.bin = null; state.img = null; state.checks = null; showChecks(); refresh();
});
for (const id of ['features', 'lang-box']) $(id).addEventListener('change', e => { if (e.target.id.endsWith('UI_LANGUAGE')) langChosen = true; saveFeatures(); state.bin = null; state.img = null; state.checks = null; showChecks(); refresh(); });
// the switches set away from this version's defaults (what `make X=...` gets)
function changed() {
  const f = features();
  return Object.fromEntries(feats.filter(x => f[x.name] !== x.default).map(x => [x.name, f[x.name]]));
}
function featureHints() {
  const f = features();
  for (const x of feats) {
    const blocked = (DEPS[x.name] || []).filter(([dep, want]) => dep in f && f[dep] !== want).map(([dep]) => NAMES[dep] || dep);
    const needs = document.querySelector('#fd-' + x.name + ' .needs');
    if (needs) needs.textContent = blocked.length && f[x.name] ? t`Has no effect without ${blocked.join(' and ')}.` : '';
  }
  appRoom();
  const set = feats.filter(x => x.name !== 'UI_LANGUAGE' && +f[x.name] !== +pageDefault(x)).length;
  $('adv-sum').textContent = t('Advanced: version, apps and features') + (set ? ' ' + t`(${set} changed by you or for your radio)` : '');
  const rel = version && index.releases.find(r => r.sha === version.sha);
  $('ver-line').textContent = !version ? t('No version loaded yet.')
    : version.sha === defaultSha(index) ? t`Version: ${rel ? rel.tag : short(version)}, the usual one.`
    : t`Version: ${rel ? rel.tag : short(version)}. This is not the usual one; change it under Advanced.`;
  $('make-cmd').textContent = (version ? `git checkout ${version.sha.slice(0, 7)} && ` : '') +
    [`make ${state.variant === 'nrfb05' ? 'ufw-nrfb05' : state.variant === 'nrfhw10' ? 'ufw-nrfhw10' : kind()?.goal === 'nrfb' ? 'ufw-nrfb' : 'ufw'} TOOLCHAIN=…`, ...Object.entries(changed()).map(([k, v]) => `${k}=${v}`)].join(' ');
}
$('b-defaults').addEventListener('click', () => {
  const saved = savedFeatures();
  for (const f of feats) delete saved[f.name];
  try { localStorage.setItem(STORE, JSON.stringify(saved)); } catch { /* */ }
  renderFeatures(); applyHw(); state.bin = null; state.img = null; state.checks = null; showChecks(); refresh();
});

// --- 3. build and combine
async function doBuild() {
  const log = logTo($('build-log'));
  $('build-log').textContent = '';
  state.building = true; state.bin = null; state.img = null; showChecks(); refresh();
  try {
    if (!version) throw new Error(t('no version loaded'));
    if (!state.variant) throw new Error(t('pick your radio in step 1 first: the two kinds get different builds'));
    const v = version, k = kind();
    if (!buildsKind(v)) throw new Error(t('this version cannot be built for NRFB radios; pick a newer one'));
    log(t`Version ${v.sha.slice(0, 10)} (${v.date}): ${v.subject}`);
    const r = await buildFirmware(BASE, v, changed(), buildName(index, v, cfgCode(feats, features())), log, k.goal);
    if (k !== kind()) throw new Error(t('the radio kind changed during the build; build again'));
    if (v !== version) throw new Error(t('the version changed during the build; build again'));
    state.bin = r.bin; state.build = r.build;
    remember(r.bin, changed(), v.sha);               // a later update then sends only what changed (remote.html)
    await combine(log);
  } catch (e) {
    log(t`FAILED: ${e.message}`);
  }
  state.building = false; refresh();
}
$('b-build').addEventListener('click', () => { $('build-details').open = true; doBuild(); });

// What step 3 flashes (state.source): the page's build, the user's own .ufw or firmware.bin, or stock V0.27 with
// the loader added (the to-stock patch alone). Each gets the same checks; every one needs the user's stock file,
// which is what proves the radio kind and that only the app window differs.
async function combine(log = logTo($('build-log'))) {
  state.img = null; state.checks = null; state.appCheck = null;
  const srcLog = s => { log(s); msg($('src-msg'), s); };
  if (!state.stock || !state.patch) { showChecks(); return; }
  try {
    if (state.source === 'build') {
      if (!state.bin) { showChecks(); return; }
      const { img, crcs, checks, slot } = await prepareImage(state.stock, state.patch, state.bin, state.variant);
      state.img = img; state.checks = checks; state.crcs = crcs; state.slot = slot; state.appCheck = state.bin;
      log(t`Combined with your stock file and loader: ${img.length} bytes, every CRC checked.`);
      msg($('src-msg'), '');
    } else if (state.source === 'stock') {
      const img = await applyPatch(state.patch, state.stock);
      state.img = img; state.crcs = ufwcheck(img); state.checks = await checkImage(img, state.stock, state.variant);
      state.build = `stock-${kind().base}-with-loader`;
      srcLog(t`Stock ${kind().stockName} with the update loader added: ${img.length} bytes. It puts Baofeng's firmware back; your channels, settings and calibration stay as they are.`);
    } else if (state.own) {
      const b = state.own;
      if (/\.bin$/i.test(state.ownName)) {
        const { img, crcs, checks, slot } = await prepareImage(state.stock, state.patch, b, state.variant);
        state.img = img; state.checks = checks; state.crcs = crcs; state.slot = slot; state.appCheck = b;
        state.build = state.ownName.replace(/\.bin$/i, '');
        srcLog(t`${state.ownName}: ${b.length} bytes, combined with your stock file and loader.`);
      } else {
        state.crcs = ufwcheck(b); state.checks = await checkImage(b, state.stock, state.variant); state.img = b;
        state.build = state.ownName.replace(/\.ufw$/i, '');
        srcLog(t`${state.ownName}: ${b.length} bytes, checked against your stock file.`);
      }
    } else {
      msg($('src-msg'), t('Load your file above.'));
    }
  } catch (e) {
    state.img = null; state.checks = null;
    srcLog(t`Not flashable: ${e.message}`);
    if (state.source !== 'build') msg($('src-msg'), t`Not flashable: ${e.message}`, 'bad');
  }
  showChecks();
}

document.querySelectorAll('input[name=source]').forEach(r => r.addEventListener('change', async () => {
  state.source = r.value;
  $('own').hidden = r.value !== 'file';
  await combine(); refresh();
}));
$('f-own').addEventListener('change', async e => {
  state.own = null; state.ownName = '';
  const f = e.target.files[0];
  if (f) {
    const b = new Uint8Array(await f.arrayBuffer());
    if (!/\.(ufw|bin)$/i.test(f.name)) msg($('m-own'), t('Pick a .ufw or a .bin file.'), 'bad');
    else if (/\.bin$/i.test(f.name) && b.length > 0x80000) msg($('m-own'), t('Too big for a firmware.bin: is this a whole flash dump? Those are not flashed from here.'), 'bad');
    else { state.own = b; state.ownName = f.name; msg($('m-own'), t`${f.name}: ${b.length.toLocaleString('en')} bytes`, 'good'); }
  }
  await combine(); refresh();
});

function showChecks() {
  $('checks').textContent = ''; $('src-checks').textContent = '';
  const box = state.source === 'build' ? $('checks') : $('src-checks');
  $('slot').hidden = !state.bin;
  if (state.bin) {
    const slot = state.slot, n = state.bin.length;
    $('slot-fill').style.width = slot ? (100 * n / slot).toFixed(1) + '%' : '0';
    $('slot-text').textContent = slot
      ? t`Radio storage: ${(100 * n / slot).toFixed(0)}% full`
      : t('Load your stock file to see how full the radio\'s storage is.');
    $('slot').title = slot ? t`firmware.bin: ${n.toLocaleString('en')} of ${slot.toLocaleString('en')} bytes`
      : t`firmware.bin: ${n.toLocaleString('en')} bytes`;
    $('slot-bar').hidden = !slot;
  }
  if (!state.checks) { $('rescue').hidden = true; return; }
  const rows = [...state.crcs.res.map(([w, ok]) => [w, ok, '']), ...state.checks];
  for (const [what, ok, detail] of rows) {
    const li = el('li');
    li.append(el('span', 'r ' + (ok ? 'ok' : 'bad'), ok ? t('OK') : t('FAIL')));
    const d = el('span', null, what);
    if (detail) d.append(el('span', 'd', ' · ' + detail));
    li.append(d);
    box.append(li);
  }
  $('rescue').hidden = !needsRescueWarning(state.checks);
  $('rescue-text').textContent = RESCUE_WARNING;
}

const suffix = () => (kind()?.goal === 'nrfb' ? '-nrfb' : '');
$('b-dl-bin').addEventListener('click', () => download(state.bin, `firmware${suffix()}.bin`));
$('b-dl-ufw').addEventListener('click', () => download(state.img, `open-uv5r-mini${suffix()}-${state.build}.ufw`));

// --- 4. flash
function flashAllowed(rescueLater = false) {
  if (!state.img || !state.variant || !hwOk() || state.flashing || !('serial' in navigator)) return false;
  if (!state.checks.every(c => c[1]) || !state.crcs.ok || !ufwcheck(state.img, state.appCheck).ok) return false;
  if (!rescueLater && needsRescueWarning(state.checks) && !$('confirm').checked) return false;
  return $('ack').checked;
}
$('ack').addEventListener('change', refresh);
$('confirm').addEventListener('change', refresh);

function canRecover() {
  return picked('hw') === '17' && state.variant === 'nrfb05' && state.source !== 'stock' && needsRescueWarning(state.checks || []);
}
$('b-flash').addEventListener('click', openSteps);

// Begin flash: the window that takes the person through it, one step at a time. The firmware is built meanwhile; the
// port is asked for on the last step's own click, which the browser needs.
const STEPS = [['cable', t('Connect the cable')], ['mode', t('Put the radio in update mode')], ['port', t('Flash')]];
let step = 0, buildFailed = false;
// Begin flash may be pressed before there is a build: it makes one. The rescue tick is asked for on the last step.
function canBegin() {
  if (state.source !== 'build' || state.img) return flashAllowed(true);
  return !!(state.stock && state.patch && state.variant && version && hwOk() && !state.building && !state.flashing
    && 'serial' in navigator && $('ack').checked);
}
function showStep() {
  STEPS.forEach(([id], i) => { $('steps-' + id).hidden = i !== step; });
  $('steps-n').textContent = t`Step ${step + 1} of ${STEPS.length}`;
  $('steps-h').textContent = STEPS[step][1];
  $('steps-back').hidden = step === 0;
  const last = step === STEPS.length - 1, ready = flashAllowed();
  const rescue = !!state.img && needsRescueWarning(state.checks);
  $('steps-rescue').hidden = !rescue;
  $('steps-rescue-text').textContent = RESCUE_WARNING;
  $('steps-confirm').checked = $('confirm').checked;
  $('steps-next').textContent = last ? t('Choose port and flash') : step === 1 ? t('It says UPDATE...') : t('Next');
  $('steps-next').disabled = last && !ready;
  if (state.building) msg($('steps-msg'), t('Building the firmware meanwhile...'));
  else if (buildFailed) msg($('steps-msg'), t('The build failed. Nothing was sent. The log is under Advanced in step 3.'), 'bad');
  else if (rescue && !$('confirm').checked && flashAllowed(true))
    msg($('steps-msg'), last ? t('Read the warning and tick the box to go on.') : t('The firmware is built and checked.'), last ? 'warn' : 'good');
  else if (ready) msg($('steps-msg'), t('The firmware is built and checked.'), 'good');
  else msg($('steps-msg'), t('This file cannot be flashed. Press Cancel and see the checks on the page.'), 'bad');
}
// The window grows out of the Begin flash button, and Cancel shrinks it back into it. The button's color goes with it
// and the words fade in once there is room. No motion for those who asked for none (prefers-reduced-motion).
function grow(back = false) {
  const box = $('steps'), btn = $('b-flash');
  if (matchMedia('(prefers-reduced-motion: reduce)').matches) return null;
  const b = btn.getBoundingClientRect(), d = box.getBoundingClientRect();
  if (!b.width || !d.width) return null;
  const small = { transformOrigin: '0 0', transform: `translate(${b.left - d.left}px, ${b.top - d.top}px) scale(${b.width / d.width}, ${b.height / d.height})`,
    backgroundColor: getComputedStyle(btn).getPropertyValue('--accent') };
  const full = { transformOrigin: '0 0', transform: 'none', backgroundColor: getComputedStyle(box).backgroundColor };
  const how = { duration: back ? 220 : 380, easing: 'cubic-bezier(.2, .8, .2, 1)', fill: back ? 'forwards' : 'none' };
  for (const e of box.children)
    e.animate(back ? [{ opacity: 1 }, { opacity: 0, offset: .4 }, { opacity: 0 }] : [{ opacity: 0 }, { opacity: 0, offset: .45 }, { opacity: 1 }], how);
  btn.style.visibility = 'hidden';                      // it has become the window
  const move = box.animate(back ? [full, small] : [small, full], how);
  move.finished.finally(() => { if (back || !box.open) btn.style.visibility = ''; });
  return move;
}
async function shrinkSteps() {
  const move = grow(true);
  if (move) await move.finished.catch(() => {});
  $('steps').close();
  for (const a of $('steps').getAnimations({ subtree: true })) a.cancel();
}
async function openSteps() {
  if (!canBegin()) return;
  step = 0; buildFailed = false;
  const need = state.source === 'build' && !state.img;
  const job = need ? doBuild() : null;
  showStep();
  $('steps').showModal();
  grow();
  if (!job) return;
  await job;
  buildFailed = !state.img;
  if (buildFailed) revealDetails($('build-details'));
  if ($('steps').open) showStep();
}
$('steps-confirm').addEventListener('change', e => { $('confirm').checked = e.target.checked; refresh(); showStep(); });
$('steps-close').addEventListener('click', shrinkSteps);
$('steps').addEventListener('cancel', e => { e.preventDefault(); shrinkSteps(); });   // Esc
$('steps').addEventListener('close', () => { $('b-flash').style.visibility = ''; });
$('steps-back').addEventListener('click', () => { step--; showStep(); });
$('steps-next').addEventListener('click', () => {
  if (step < STEPS.length - 1) { step++; showStep(); return; }
  $('steps').close();
  startFlash(false);
});
$('b-recovery').addEventListener('click', () => startFlash(true));
$('ack-recovery').addEventListener('change', refresh);
// Only offer a second write for the exact session that just failed verification.
// Validate the recovery image before offering it. The original download stays intact.
async function recoveryOffer(link, original) {
  const { img, stock, patch, source } = original;
  const matches = () => !original.disconnected && canRecover() &&
    state.img === img && state.stock === stock && state.patch === patch && state.source === source;
  if (!matches()) return null;
  const image = await makeRecovery(stock, patch, img);
  if (!matches()) return null;
  return {
    title: t('NRFB V0.05 · Verification failed (0x88)'),
    detail: t('Keep this radio powered and connected. Only continue for original NRFB V0.05 on hardware V1.7. One experimental retry rewrites the firmware using the same files and port. The loader checks the application but skips the last 436 bytes sent and the retained resources. Recovery can fail.'),
    label: t('Retry with recovery'),
    option: t('Check the cable first (optional, 2–5 min). A failed check stops recovery.'),
    run(checkCable) {
      if (!matches() || !flashAllowed()) {
        working.begin(t('Recovery'));
        working.end(t('The connection or selection changed. Nothing sent. Save the log and check the radio.'), 'bad');
        return;
      }
      startFlash(true, { port: link.port, signals: link.signals, image, checkCable });
    },
  };
}
async function startFlash(recovery, retry = null) {
  if (!flashAllowed()) return;
  if (recovery && !retry && (!canRecover() || !$('ack-recovery').checked ||
      !confirm(t('Experimental recovery writes firmware. Confirm original NRFB V0.05 HW V1.7, a previous full 960-block failure with 0x88, and a waiting loader. Continue?')))) return;
  const checkCable = recovery && (retry ? retry.checkCable : $('check-cable').checked);
  $('check-cable').checked = false;
  const {img, stock, patch} = state;
  const original = { img, stock, patch, source: state.source, disconnected: false };
  const onDisconnect = () => { original.disconnected = true; };
  $('ack-recovery').checked = false;
  const log = logTo($('flash-log'));
  if (retry) {
    const marker = t('--- Confirmed recovery attempt on the same port ---');
    log(marker);
    state.trace.push(marker);
  } else {
    $('flash-log').textContent = '';
    state.trace = [];
  }
  state.cancel = false; state.flashing = true; refresh();
  $('progress').hidden = false;
  working.begin(recovery ? t('Experimental recovery') : t('Flashing the radio'), t('Starting. Keep the radio connected and switched on.'));
  const log0 = log, show = line => { log0(line); working.line(line); };
  let link, last = [t('Stopped.'), 'bad'], offer = null, failedVerification = false;
  try {
    const port = retry ? retry.port : await navigator.serial.requestPort();
    if (retry && !(await navigator.serial.getPorts()).includes(port))
      throw Error(t('The previous cable port is no longer available. Nothing sent.'));
    const image = retry ? retry.image : recovery ? await makeRecovery(stock, patch, img) : img;
    if (recovery) state.trace.push(t`Experimental NRFB V0.05 recovery · SHA-256 ${await sha256(image)}`);
    link = new WebSerialLink(port);
    if (retry) link.signals = retry.signals;
    if (!recovery) port.addEventListener('disconnect', onDisconnect);
    link.recovery = recovery;
    if (recovery) link.report = line => state.trace.push(line);
    await link.open(APP_BAUD);
    if (checkCable) {
      working.say(t('Checking the cable at 9600 baud. Keep this tab visible. Recovery starts if the check passes.'));
      working.cancelCheck(() => { state.cancel = true; });
    }
    const [ok, text, fullVerificationFailure] = await flashRadio(link, image, {
      recovery, checkCable,
      checked: () => { working.cancelCheck(null); working.say(t('Cable check passed. Starting recovery.')); },
      log: show, progress: p => { $('progress').value = p; working.progress(p, 1); }, cancelled: () => state.cancel,
      trace: l => state.trace.push(l),
      updateKey: document.querySelector('input[name=hw]:checked')?.value === 'other' ? t('PTT-B') : t('PTT-A'),
    });
    log(ok ? t`OK: ${text}` : t`NOT DONE: ${text}`);
    failedVerification = fullVerificationFailure;
    if (ok && state.source !== 'stock') countInstall('flash', state.variant);
    if (recovery || failedVerification) state.trace.push(text);
    last = [ok ? t`OK: ${text}` : t`NOT DONE: ${text}`, ok ? 'good' : 'bad'];
  } catch (e) {
    log(t`Stopped: ${e.message}`);
    last = [t`Stopped: ${e.message}`, 'bad'];
    if (recovery) state.trace.push(last[0]);
    if (/open.*port|port.*open/i.test(e.message)) log(t('Close other programs using the cable port before trying to open it again.'));
  }
  if (link) await link.close();
  if (failedVerification && !recovery && !state.cancel) {
    try {
      offer = await recoveryOffer(link, original);
      if (offer) last[0] = t('All 960 blocks were sent. The loader could not verify the update.');
    } catch (e) {
      last[0] += ' ' + t('Recovery unavailable.') + ' ' + e.message;
      log(last[0]);
    }
  }
  const unwatch = () => link?.port.removeEventListener('disconnect', onDisconnect);
  if (offer) offer.dispose = unwatch;
  else unwatch();
  working.end(...last, offer);
  state.flashing = false; refresh();
}
$('b-cancel').addEventListener('click', () => { state.cancel = true; });
$('b-dl-trace').addEventListener('click', () => download(state.trace.join('\n') + '\n', 'flash-log.txt', 'text/plain'));

// --- 5. radio tools: the power-on picture (lib/radio.js, program.c "P"/"Q")
let pic = null;
async function withProgLink(job) {
  if (!('serial' in navigator)) throw new Error(t('This browser has no Web Serial (use Chrome or Edge on a computer).'));
  const port = await navigator.serial.requestPort();
  const link = new WebSerialLink(port);
  await link.open(PROG_BAUD);
  try { return await job(link); } finally { await link.close(); }
}
async function showPic() {
  const f = $('f-pic').files[0];
  pic = f ? await pictureFrom(f, $('pic-fit').checked ? 'contain' : 'cover') : null;
  if (pic) drawRgb565($('pic'), pic);
  $('b-pic-up').disabled = !pic; $('b-pic-dl').disabled = !pic;
}
$('f-pic').addEventListener('change', () => showPic().catch(e => msg($('pic-msg'), t`Not a picture: ${e.message}`, 'bad')));
$('pic-fit').addEventListener('change', () => showPic().catch(() => {}));
// the button that was pressed becomes the bar while the radio is busy with it
let picBar = null;
const stay = e => { e.preventDefault(); e.returnValue = ''; };
async function picJob(id, what, job, writing = false) {
  const btns = ['b-pic-up', 'b-pic-read', 'b-pic-off'];
  for (const b of btns) $(b).disabled = true;
  msg($('pic-msg'), writing ? t('Keep the radio connected and this page open.') : '');
  if (writing) addEventListener('beforeunload', stay);
  picBar = buttonBar($(id), what);
  try { await withProgLink(job); }
  catch (e) { msg($('pic-msg'), e.message, 'bad'); }
  await picBar.done();
  picBar = null;
  removeEventListener('beforeunload', stay);
  $('b-pic-up').disabled = !pic; $('b-pic-read').disabled = false; $('b-pic-off').disabled = false;
}
const picProgress = p => picBar?.progress(p);
$('b-pic-up').addEventListener('click', () => picJob('b-pic-up', t('Uploading'), async link => {
  await writePicture(link, pic, { progress: picProgress });
  msg($('pic-msg'), t('Done and read back. Switch the radio off and on to see it.'), 'good');
}, true));
$('b-pic-off').addEventListener('click', () => picJob('b-pic-off', t('Removing'), async link => {
  if (!confirm(t('Remove the power-on picture from the radio? Its own boot picture is gone after this unless you have a copy (Read from radio first).'))) {
    msg($('pic-msg'), t('Nothing removed.'));
    return;
  }
  await writePicture(link, BLANK_PICTURE(), { progress: picProgress });
  msg($('pic-msg'), t('Removed: the radio starts straight on its main screen.'), 'good');
}, true));
$('b-pic-read').addEventListener('click', () => picJob('b-pic-read', t('Reading'), async link => {
  pic = await readPicture(link, { progress: picProgress });
  drawRgb565($('pic'), pic);
  $('b-pic-dl').disabled = false; $('b-pic-up').disabled = false;
  msg($('pic-msg'), pic.every(x => x === 0xFF) ? t('The radio has no picture.') : t('Read the picture from the radio.'), 'good');
}));
$('b-pic-dl').addEventListener('click', () => download(pic, 'power-on-picture-128x128-rgb565.bin'));

function refresh() {
  if (!meta) return;
  featureHints();
  $('b-build').disabled = state.building || !version || !state.variant;
  for (const e of document.querySelectorAll('input[name=hw], input[name=fwv], input[name=rkind]')) e.disabled = state.building || state.flashing;
  $('ver').disabled = state.building;
  $('b-dl-bin').disabled = !state.bin;
  $('b-dl-ufw').disabled = !state.img || state.source !== 'build';
  $('recovery').hidden = state.variant !== 'nrfb05';
  if (!canRecover() || !state.img || state.img !== state.confirmedImage) {
    $('ack-recovery').checked = false;
    $('check-cable').checked = false;
  }
  $('check-cable').disabled = state.flashing || !$('ack-recovery').checked;
  if ($('check-cable').disabled) $('check-cable').checked = false;
  state.confirmedImage = state.img;
  $('b-flash').disabled = !canBegin() || $('ack-recovery').checked;
  $('b-recovery').disabled = !flashAllowed() || !canRecover() || !$('ack-recovery').checked;
  $('b-cancel').disabled = !state.flashing;
  $('b-dl-trace').disabled = !state.trace.length;
  const s = $('serial-msg');
  if (!('serial' in navigator)) msg(s, t('This browser has no Web Serial: flashing needs Chrome or Edge on a desktop computer. You can still build and download the .ufw.'), 'bad');
  else if (state.img && !state.checks.every(c => c[1])) msg(s, t('A check failed: this image will not be flashed.'), 'bad');
  else if (!canBegin() && !state.flashing) msg(s, !state.variant || !hwOk() ? t('Begin flash unlocks once step 1 is answered.')
    : !(state.stock && state.patch) ? t('Begin flash unlocks once both files in step 1 are loaded.')
    : state.source !== 'build' && !state.img ? t('Begin flash unlocks once your file is loaded and passes every check.')
    : t('Tick the box above to unlock Begin flash.'));
  else msg(s, '');
  $('files-msg').className = 'msg ' + (state.stock && state.patch ? 'good' : state.fetching ? '' : 'warn');
  $('files-msg').textContent = state.stock && state.patch ? t('The two files the page needs are loaded and checked.')
    : state.fetching ? t('Downloading the two files the page needs...') : t('A file is missing. See Advanced below.');
  status();
}

// the strip at the top: where each step stands
function status() {
  const set = (id, text, kind = '') => { $(id).textContent = text; $(id).className = 'v ' + kind; };
  set('st-radio', state.variant ? `${kind().label} ${kind().stockName}` : t('not chosen'), state.variant ? 'ok' : '');
  set('st-stock', state.stock ? t`${kind().stockName}, checked` : t('not loaded'), state.stock ? 'ok' : '');
  set('st-patch', state.patch ? kind().loaderText : t('not loaded'), state.patch ? 'ok' : '');
  const rel = version && index.releases.find(r => r.sha === version.sha);
  set('st-ver', version ? (rel ? rel.tag : version.sha.slice(0, 7)) : t('none'), version ? 'ok' : 'bad');
  set('st-fw', state.building ? t('building...') : state.bin ? state.bin.length.toLocaleString('en') + ' B' : t('not built'),
    state.bin ? 'ok' : '');
  if (!state.checks) set('st-checks', '–');
  else {
    const all = [...state.crcs.res, ...state.checks], bad = all.filter(c => !c[1]).length;
    set('st-checks', bad ? t`${bad} failed` : t`${all.length} passed`, bad ? 'bad' : 'ok');
  }
}

(async () => {
  meta = await fetch(BASE + 'meta.json').then(r => r.json());
  $('build-id').textContent = meta.build;
  index = await loadIndex(BASE);
  setTimeout(() => prefetchToolchain(BASE), 3000);   // the page builds: have the compiler ready
  let start = defaultSha(index);
  // the version chosen last time, unless a newer release came out since: then the newest
  try { const [newest, s] = (localStorage.getItem('uv5r-version') || '').split(' '); if (s && newest === start) start = s; } catch { /* */ }
  const asked = new URLSearchParams(location.search).get('version');   // ?version=<hash, branch or tag>
  await pickVersion(asked || start);
  if (!version && (asked || start) !== defaultSha(index)) await pickVersion(defaultSha(index));
})();

$('phone-note').hidden = 'serial' in navigator;
if (new URLSearchParams(location.search).get('version')) $('adv-fold').open = true;
if (!('serial' in navigator)) revealDetails($('build-fold'));   // building and downloading is what this device can do
