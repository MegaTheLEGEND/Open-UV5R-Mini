// Web pages of apps: shown under the link bar while their app is open on the radio (docs/WEB-APPS.md).
import { openApp, radioName, sendable } from './lib/webapp.js';

const $ = id => document.getElementById(id);
let link = null, list = {}, shown = '', closed = '', timer = null, busy = () => false, asking = false, seen = 0;
const ready = fetch('webapps/index.json', { cache: 'no-cache' }).then(r => (r.ok ? r.json() : {})).then(j => { list = j.apps || {}; }).catch(() => {});

const named = open => Object.keys(list).find(n => radioName(n) === open) || '';
export const hasPage = name => !!list[name];

function hide() {
  shown = '';
  if (document.fullscreenElement) document.exitFullscreen().catch(() => {});
  $('web-app').hidden = true;
  $('web-frame').srcdoc = '';
}

async function show(name) {
  shown = name;
  try {
    const r = await fetch('webapps/' + list[name].file, { cache: 'no-cache' });
    if (!r.ok) throw new Error(r.status);
    const html = await r.text();
    if (shown !== name) return;
    $('web-title').textContent = list[name].title || name;
    $('web-frame').srcdoc = html;
    $('web-app').hidden = false;
  } catch { if (shown === name) hide(); }
}

// what is open on the radio now: its page comes and goes with it
async function look() {
  if (!link || asking || busy() || !Object.keys(list).length) return;
  const l = link;
  asking = true;
  try {
    const open = openApp(await l.cmd('state'));
    if (l !== link) return;
    const name = named(open);
    seen = name ? performance.now() : 0;
    if (name !== closed) closed = '';
    if (name && name !== shown && name !== closed) show(name);
    else if (!name && shown) hide();
  } catch { /* no reply: the next look */ }
  finally { asking = false; }
}

// the apps page's Open button. -> false: the radio did not open it
export async function openOnRadio(name) {
  if (!link) return false;
  closed = '';
  try { await link.cmd('open ' + name, 8000); } catch { return false; }
  await look();
  return true;
}

addEventListener('message', async e => {
  const f = $('web-frame'), m = e.data;
  if (e.source !== f.contentWindow || !shown || !link || m?.radio !== 'send') return;
  const reply = o => f.contentWindow?.postMessage({ radio: 'reply', id: m.id, ...o }, '*');
  if (busy()) return reply({ error: 'the radio is busy' });
  if (!sendable(m.text)) return reply({ error: 'one line of up to 180 plain characters' });
  const l = link, name = shown;
  try {
    if (performance.now() - seen > 600) {      // is it still this app? asked at most twice a second
      if (named(openApp(await l.cmd('state'))) !== name) return reply({ error: 'the app is not open on the radio' });
      seen = performance.now();
    }
    reply({ lines: await l.cmd('app ' + m.text) });
  } catch (err) { reply({ error: err.message }); }
});

export async function connected(l, isBusy) {
  link = l; busy = isBusy; closed = '';
  const before = l.onEvent;
  l.onEvent = line => {                    // "#msg text" from the app (MON_Event)
    before(line);
    if (shown && line.startsWith('msg ')) $('web-frame').contentWindow?.postMessage({ radio: 'msg', text: line.slice(4) }, '*');
  };
  await ready;
  clearInterval(timer);
  timer = setInterval(look, l.ble ? 2000 : 1000);
}

export function disconnected() {
  clearInterval(timer);
  link = null;
  hide();
}

// the whole screen, without the browser's bars (not on every phone)
$('web-full').hidden = !document.fullscreenEnabled;
$('web-full').addEventListener('click', () => (document.fullscreenElement ? document.exitFullscreen() : $('web-app').requestFullscreen()).catch(() => {}));

$('web-close').addEventListener('click', () => { closed = shown; hide(); });
