// The Make tab of remote.html: write an app in C, build it here in the browser, put it into the connected radio. docs/MAKE-APPS.md.
// apps.js has the radio and does the sending; lib/userapp.js builds.
import { loadToolchain, startWorker } from './lib/build.js';
import { loadIndex, loadVersion } from './lib/versions.js';
import { buildUser, complaints, nameOf, SRC, HEADER, ID_MIN } from './lib/userapp.js';
import { APPS } from './lib/appinfo.js';
import { verText } from './lib/patch.js';
import { installOwn, radioApps, marketVersion } from './apps.js';

const $ = id => document.getElementById(id);
const BASE = new URL('.', import.meta.url).href;
const STORE = 'uv5r-own-apps';                      // {draft, apps: {NAME: code}}
const EXAMPLES = { hello: 'HELLO: the smallest one', dice: 'DICE: drawing and random numbers', watch: 'WATCH: the receiver' };
let busy = false, loaded = '';

const load = () => { try { return { apps: {}, ...JSON.parse(localStorage.getItem(STORE) || '{}') }; } catch { return { apps: {} }; } };
const save = s => { try { localStorage.setItem(STORE, JSON.stringify(s)); } catch { /* private window, or full */ } };
function msg(t, kind = '') { $('mk-msg').textContent = t; $('mk-msg').className = 'msg ' + kind; }
function log(t) { const l = $('mk-log'); l.textContent += t + '\n'; l.scrollTop = l.scrollHeight; }
function el(tag, cls, text) { const e = document.createElement(tag); if (cls) e.className = cls; if (text != null) e.textContent = text; return e; }

// --- the text
const code = () => $('mk-code').value;
function setCode(t) { $('mk-code').value = t.replace(/\r/g, ''); loaded = code(); lines(); keep(); marks([]); }
function lines() {
  const n = code().split('\n').length;
  if ($('mk-nums').childElementCount === n) return;
  $('mk-nums').replaceChildren(...Array.from({ length: n }, (_, i) => el('span', '', String(i + 1))));
}
function keep() { const s = load(); s.draft = code(); save(s); }
function marks(list) {
  for (const s of $('mk-nums').children) s.className = '';
  for (const c of list) $('mk-nums').children[c.line - 1]?.classList.add(c.kind);
  $('mk-errors').replaceChildren(...list.map(c => {
    const li = el('li'), b = el('button', c.kind, `Line ${c.line}: ${c.text}`);
    b.type = 'button';
    b.onclick = () => goTo(c.line);
    li.append(b);
    return li;
  }));
}
function goTo(line) {
  const t = $('mk-code'), rows = code().split('\n'), at = rows.slice(0, line - 1).reduce((a, r) => a + r.length + 1, 0);
  t.focus();
  t.setSelectionRange(at, at + rows[line - 1].length);
  t.scrollTop = Math.max(0, (line - 6) * parseFloat(getComputedStyle(t).lineHeight));
}
const changed = () => code() !== loaded && code().trim() !== '';
const sure = () => !changed() || confirm('Throw away what is in the editor? Build it once or save it as a file to keep it.');

function list() {
  const s = load(), box = $('mk-open');
  box.replaceChildren(new Option('Open…', ''));
  const group = (title, items) => {
    if (!items.length) return;
    const g = document.createElement('optgroup');
    g.label = title;
    g.append(...items.map(([v, t]) => new Option(t, v)));
    box.append(g);
  };
  group('Yours, kept in this browser', Object.keys(s.apps).sort().map(n => ['own:' + n, n]));
  group('Examples', Object.entries(EXAMPLES).map(([k, t]) => ['ex:' + k, t]));
  $('mk-forget').hidden = !s.apps[nameOf(code())];
}

// --- building
async function sources() {
  const index = await loadIndex(BASE);
  const v = await loadVersion(BASE, index, marketVersion() || index.head);
  if (!('src/module/map.h' in v.files)) throw new Error('this site has no version to build apps against');
  const files = { ...v.files };
  if (!files[HEADER]) {                            // a version from before there was one: the newest one's does for it
    const n = await loadVersion(BASE, index, index.head);
    if (!n.files[HEADER]) throw new Error('this site can\'t build apps yet');
    files[HEADER] = n.files[HEADER];
  }
  return files;
}

async function build(mods) {
  const text = code(), name = nameOf(text);
  $('mk-log').textContent = '';
  marks([]);
  msg('Building. The first time downloads the compiler (21 MB).');
  const files = await sources(), tc = await loadToolchain(BASE, log);
  const w = startWorker(tc, { ...files, [SRC]: text }), out = [];
  try {
    await w.ready;
    const m = await buildUser({ files, code: text, mods, taken: APPS.map(a => a.name), log: l => { out.push(l); log(l); },
      compile: job => w.call('compile', { job }), link: (plan, objs) => w.call('link', { plan, objs }) });
    const s = load();
    s.apps[name] = text;
    save(s);
    loaded = text;
    list();
    log(`${m.name} ${verText(m.ver)}: ${m.size} bytes, at ${m.at.toString(16)}, number ${m.id}`);
    if (m.over.length) log('It sits where an app of the site would go, which can\'t be installed until this one is deleted.');
    return m;
  } finally {
    w.stop();
    const c = complaints(out);
    marks(c);
    if (c.some(x => x.kind === 'error')) goTo(c.find(x => x.kind === 'error').line);
  }
}

async function run(fn) {
  if (busy) return;
  busy = true; state();
  try { await fn(); } catch (e) { msg('Not done: ' + e.message, 'bad'); log('Not done: ' + e.message); }
  busy = false; state();
}
function state() {
  $('mk-build').disabled = busy;
  $('mk-put').disabled = busy || !radioApps();
  $('mk-put').title = radioApps() ? '' : 'Connect a radio first';
}

$('mk-build').addEventListener('click', () => run(async () => {
  const m = await build(radioApps());
  msg(`${m.name} builds: ${m.size} bytes.${radioApps() ? '' : ' Connect a radio to install it.'}`, 'good');
}));
$('mk-put').addEventListener('click', () => run(async () => {
  if (!$('mk-ok').checked) { msg('Read the note above the buttons and tick it first.', 'bad'); return; }
  const m = await build(radioApps());
  const back = radioApps()?.find(x => x.id === m.id);
  msg(`Press MENU on the radio to ${back ? 'replace' : 'install'} ${m.name}.`);
  await installOwn(m, (t, kind) => msg(t, kind), (a, b) => { $('mk-bar').hidden = false; $('mk-bar').max = b; $('mk-bar').value = a; });
  $('mk-bar').hidden = true;
}));

$('mk-code').addEventListener('input', () => { lines(); keep(); });
$('mk-code').addEventListener('scroll', () => { $('mk-nums').scrollTop = $('mk-code').scrollTop; });
$('mk-code').addEventListener('keydown', e => {
  if (e.key !== 'Tab' || e.shiftKey || e.ctrlKey || e.altKey) return;
  if (e.target.dataset.esc) return;                // after Escape, Tab leaves the editor (keyboard users)
  e.preventDefault();
  document.execCommand('insertText', false, '\t');
});
$('mk-code').addEventListener('keyup', e => { if (e.key === 'Escape') e.target.dataset.esc = '1'; else if (e.key !== 'Tab') delete e.target.dataset.esc; });
$('mk-open').addEventListener('change', async e => {
  const [what, name] = e.target.value.split(/:(.*)/s);
  e.target.value = '';
  if (!what || !sure()) return;
  try {
    setCode(what === 'own' ? load().apps[name] : await (await fetch(`examples/${name}.c`)).text());
    msg('');
  } catch (err) { msg(err.message, 'bad'); }
  list();
});
$('mk-forget').addEventListener('click', () => {
  const s = load(), n = nameOf(code());
  if (!s.apps[n] || !confirm(`Forget the kept copy of ${n}? What is in the editor stays.`)) return;
  delete s.apps[n];
  save(s);
  list();
});
$('mk-load').addEventListener('click', () => $('mk-file').click());
$('mk-file').addEventListener('change', async e => {
  const f = e.target.files[0];
  e.target.value = '';
  if (f && sure()) { setCode(await f.text()); msg(''); list(); }
});
$('mk-save').addEventListener('click', () => {
  const a = document.createElement('a');
  a.href = URL.createObjectURL(new Blob([code()], { type: 'text/plain' }));
  a.download = (nameOf(code()).toLowerCase().replace(/[^a-z0-9]+/g, '-') || 'app') + '.c';
  a.click();
  setTimeout(() => URL.revokeObjectURL(a.href), 10000);
});

// --- start
let started = false;
export async function shown(on) {
  if (!on) return;
  state();
  if (started) return;
  started = true;
  const d = load().draft;
  if (d) setCode(d);
  else try { setCode(await (await fetch('examples/hello.c')).text()); } catch { /* offline */ }
  list();
}
export function linkChanged() { state(); }
