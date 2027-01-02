// The site's language. English is written in the pages and the scripts; lang/<code>.json maps the English text to
// another language (web/tools/i18n.py lists what there is to translate). A phrase with no translation stays in English.
//
// Text in the HTML needs no marking: the English itself is the key. Elements inside a sentence are numbered, so
// "Hold <kbd>8</kbd> down" has the key "Hold <0>8</0> down", and the elements are moved, never remade, so their
// listeners stay. translate="no" leaves a part alone (channel names, logs, the radio's screen).
// Text made by a script is marked there: t`${n} apps picked` has the key "{0} apps picked".

// code, the number the firmware knows it by (UI_LANGUAGE in features.mk), its own name
export const LANGS = [['en', 0, 'English'], ['es', 1, 'Español'], ['de', 2, 'Deutsch'], ['pl', 3, 'Polski'], ['cs', 4, 'Čeština'],
  ['ru', 5, 'Русский'], ['it', 6, 'Italiano'], ['fr', 7, 'Français'], ['tr', 8, 'Türkçe'], ['zh', 9, '简体中文']];
const STORE = 'uv5r-lang';
const known = c => LANGS.some(l => l[0] === c);

function pick() {
  let saved = null;
  try { saved = localStorage.getItem(STORE); } catch { /* private window */ }
  if (saved && known(saved)) return saved;
  for (const l of globalThis.navigator?.languages || []) {
    const c = l.toLowerCase().split('-')[0];
    if (known(c)) return c;
  }
  return 'en';
}
export const lang = pick();
export const radioLanguage = () => LANGS.find(l => l[0] === lang)[1];

const page = typeof document !== 'undefined' && typeof document.querySelector === 'function';
let dict = {};
if (page && lang !== 'en') {
  try {
    const r = await fetch(new URL(`../lang/${lang}.json`, import.meta.url));
    if (r.ok) dict = await r.json();
  } catch { /* stays in English */ }
}

const has = k => Object.hasOwn(dict, k) && dict[k] && dict[k] !== k;

/** t`text ${value}` or t('text'): the phrase in the site's language. */
export function t(strings, ...values) {
  const key = typeof strings === 'string' ? strings : strings.reduce((a, s, i) => a + '{' + (i - 1) + '}' + s);
  const out = has(key) ? dict[key] : key;
  return values.length ? out.replace(/\{(\d+)\}/g, (m, i) => (i < values.length ? String(values[i]) : m)) : out;
}

const SKIP = new Set(['SCRIPT', 'STYLE', 'CODE', 'PRE', 'SVG', 'TEXTAREA', 'NOSCRIPT']);
const ATTRS = ['title', 'aria-label', 'alt', 'placeholder'];
const skipped = e => SKIP.has(e.tagName.toUpperCase()) || e.getAttribute('translate') === 'no';
const squash = s => s.replace(/\s+/g, ' ');

/** An element's text as a key, and its element children in the order of their numbers. web/tools/i18n.py does the same. */
function keyOf(el) {
  const parts = [];
  const walk = node => {
    let out = '';
    for (const c of node.childNodes) {
      if (c.nodeType === 3) out += c.data;
      else if (c.nodeType === 1) {
        const n = parts.push(c) - 1;
        const inner = skipped(c) ? '' : walk(c);
        out += inner ? `<${n}>${inner}</${n}>` : `<${n}/>`;
      }
    }
    return out;
  };
  return { key: squash(walk(el)).trim(), parts };
}

function fill(el, text, parts) {
  const stack = [{ node: el, kids: [] }];
  const close = () => { const s = stack.pop(); s.node.replaceChildren(...s.kids); };
  for (const bit of text.split(/(<\/?\d+\/?>)/)) {
    if (!bit) continue;
    const m = /^<(\/?)(\d+)(\/?)>$/.exec(bit), top = stack[stack.length - 1];
    if (!m) top.kids.push(document.createTextNode(bit));
    else if (m[1]) { if (stack.length > 1) close(); }
    else {
      const child = parts[+m[2]];
      if (!child) continue;
      top.kids.push(child);
      if (!m[3]) stack.push({ node: child, kids: [] });
    }
  }
  while (stack.length) close();
}

const done = new WeakMap();   // element -> the text it was given, so it isn't translated twice

function element(el) {
  if (skipped(el)) return;
  for (const a of ATTRS) {
    const v = el.getAttribute(a);
    if (v && has(squash(v).trim())) el.setAttribute(a, dict[squash(v).trim()]);
  }
  const texts = [...el.childNodes].filter(c => c.nodeType === 3 && c.data.trim());
  if (texts.length && done.get(el) !== el.textContent) {
    const { key, parts } = keyOf(el);
    if (has(key)) {
      fill(el, dict[key], parts);
      done.set(el, el.textContent);
    } else {
      for (const c of texts) {             // a script may have added an element beside a known text
        const k = squash(c.data).trim();
        if (has(k)) c.data = c.data.replace(c.data.trim(), () => dict[k]);
      }
    }
  }
  for (const c of el.children) element(c);
}

function chooser(row) {
  if (!row) return;
  const box = document.createElement('select');
  box.className = 'lang-pick';
  box.setAttribute('aria-label', t('Language'));
  box.setAttribute('translate', 'no');
  for (const [code, , name] of LANGS) box.append(new Option(name, code, false, code === lang));
  box.addEventListener('change', () => {
    try { localStorage.setItem(STORE, box.value); } catch { /* private window */ }
    location.reload();
  });
  row.append(box);
}

if (page) {
  chooser(document.querySelector('header.top .top-row'));
  chooser(document.querySelector('[data-lang-slot]'));
  if (lang !== 'en') {
    document.documentElement.lang = lang;
    element(document.body);
    if (has(document.title)) document.title = dict[document.title];
    new MutationObserver(list => {
      for (const m of list) {
        if (m.type === 'childList') {
          const e = m.target;
          if (e.nodeType === 1 && !e.closest('[translate="no"], pre, code, textarea, svg')) element(e);
        } else {
          const e = m.type === 'attributes' ? m.target : m.target.parentElement;
          if (e && !e.closest('[translate="no"], pre, code, textarea, svg')) element(e);
        }
      }
    }).observe(document.body, { subtree: true, childList: true, characterData: true, attributes: true, attributeFilter: ATTRS });
  }
}
