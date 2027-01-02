// The statistics page: the totals GitHub counts (lib/installs.js, and the remote app's release files), and the daily
// history the apps repository keeps on its branch "stats" (.github/scripts/app-issues.mjs).
import './visit.js';
import { counts, tally } from './counts.js';
import { appSlug } from './installs.js';
import { COUNTS, countOf, issuesUrl } from './issues.js';
import { t } from './i18n.js';

const $ = id => document.getElementById(id);
const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text != null) e.textContent = text; return e; };
const HISTORY = 'https://raw.githubusercontent.com/MegaTheLEGEND/UV-5R-Mini-Apps/stats/history.json';

// rows [[label, number]] as bars, the longest full
function bars(id, rows) {
  rows = rows.filter(r => r[1] > 0);
  $('b-' + id).hidden = !rows.length;
  if (!rows.length) return;
  const max = Math.max(...rows.map(r => r[1]));
  $('s-' + id).replaceChildren(...rows.map(([name, n]) => {
    const row = el('div', 'stat'), bar = el('i');
    bar.style.width = `${Math.max(1, n / max * 100)}%`;
    const track = el('span', 'track');
    track.append(bar);
    row.append(el('span', null, name), track, el('b', null, n.toLocaleString()));
    return row;
  }));
}

function totals(list) {
  $('s-totals').replaceChildren(...list.filter(t => t[1] > 0).map(([name, n, more]) => {
    const d = el('div');
    d.append(el('dt', null, t(name)), el('dd', null, n.toLocaleString()));
    if (more) d.append(el('dd', 'more', t`+${more.toLocaleString()} that day`));
    return d;
  }));
}

// each app: installs, people it works for, open issues (the thumbs of the apps page). Only apps with something to show
let shown = null;   // what apps() drew last, for a change of version
function apps(c, j) {
  shown = [c, j];
  const { byApp, byVer, up, down } = c, ver = $('s-ver').value;
  const names = new Map(Object.keys({ ...byApp, ...up, ...down }).map(s => [s, s.replace(/-/g, ' ').toUpperCase()]));
  for (const n of [...Object.values(j?.names || {}), ...Object.keys(j?.apps || {})]) names.set(appSlug(n), n);
  const rows = [...names].map(([slug, name]) => {
    const n = countOf(j?.apps || {}, name);
    return { name, installs: (ver ? byVer[ver]?.[slug] : byApp[slug]) || 0, up: (j ? n.works : 0) + (up[slug] || 0), down: down[slug] || 0, open: j ? n.open : 0 };
  }).filter(r => r.installs || (!ver && (r.up || r.down || r.open)))
    .sort((a, b) => b.installs - a.installs || b.up - a.up || a.down - b.down || a.name.localeCompare(b.name));
  $('b-apps').hidden = !rows.length && !ver;
  $('b-apps').classList.toggle('past', !j);
  $('s-ver-note').hidden = !ver;
  const total = rows.reduce((n, r) => n + r.installs, 0);
  $('s-app-total').textContent = t`Total installs: ${total.toLocaleString()}`;
  $('s-apps').replaceChildren(...rows.map(r => {
    const tr = el('tr'), link = el('a', null, r.name), name = el('td');
    link.href = issuesUrl(r.name); link.target = '_blank'; link.rel = 'noopener';
    name.append(link);
    tr.append(name, ...[r.installs, r.up, r.down, r.open].map(n => el('td', n ? null : 'none', n.toLocaleString())));
    return tr;
  }));
}

$('s-ver').addEventListener('change', () => shown && apps(...shown));

const issues = fetch(COUNTS).then(r => r.ok ? r.json() : null).catch(() => null);
const top = o => Object.entries(o).sort((a, b) => b[1] - a[1]);
let live = null;   // the numbers as GitHub has them now

function groups(c) {
  bars('radios', top(c.radios));
  bars('from', top(c.from));
  bars('use', top(c.use));
}

function now() {
  const c = live;
  totals([['total radios flashed', c.flashed], ['total radio updates', c.updated], ['total apps installed', c.apps], ['total app downloads', c.downloads]]);
  groups(c);
  issues.then(j => live === c && !$('s-date').value && apps(c, j));
  bars('remote', top(c.platforms));
  $('s-msg').hidden = !c.failed;
  if (c.failed) $('s-msg').textContent = t('GitHub did not give all the numbers. Try again in an hour.');
}

counts().then(c => { live = c; if (!$('s-date').value) now(); });

// the history keeps each tally file's count at the end of a day (days change at midnight UTC)
const asOf = day => tally(Object.entries(day.files).map(([name, n]) => ({ name: name + '.txt', download_count: n })));

function past(h, days, date) {
  // a day on which nothing changed has no entry: the one before it stands
  const i = days.findLastIndex(d => d <= date);
  if (i < 0) return;
  const c = asOf(h[days[i]]), before = days[i] === date && i ? asOf(h[days[i - 1]]) : null;
  totals([['total radios flashed', 'flashed'], ['total radio updates', 'updated'], ['total apps installed', 'apps']]
    .map(([name, k]) => [name, c[k], before ? c[k] - before[k] : 0]));
  groups(c);
  apps(c, null);
  $('b-remote').hidden = true;   // GitHub keeps no history of the release files
  $('s-msg').hidden = true;
}

fetch(HISTORY).then(r => r.ok ? r.json() : null).then(h => {
  if (!h) return;
  const days = Object.keys(h).sort(), input = $('s-date'), back = $('s-now');
  if (!days.length) return;
  input.min = days[0];
  input.max = new Date().toISOString().slice(0, 10);
  $('s-pick').hidden = false;
  input.addEventListener('change', () => {
    back.hidden = !input.value;
    if (input.value) past(h, days, input.value);
    else if (live) now();
  });
  back.addEventListener('click', () => { input.value = ''; input.dispatchEvent(new Event('change')); });
}).catch(() => {});
