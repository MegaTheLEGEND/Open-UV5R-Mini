// How many radios get this firmware. GitHub counts the downloads of every file of a release, so a finished flash downloads one of
// a few tiny files of the release "installs" of the apps repository, and its download count is the number. No service of ours.
// The file's name says which radio it is, by its stock firmware, nothing else; GitHub sees a download, as it does for the page itself. This browser remembers that it
// has counted a radio, so flashing the same one again counts as "again". A radio that is updated only says NRF or NRFB: V0.04 and
// V0.05 run the same firmware. Its .github/scripts/app-issues.mjs puts the
// numbers in the file the Apps page reads (issues.json, "installs").
const FILES = 'https://github.com/MegaTheLEGEND/UV-5R-Mini-Apps/releases/download/installs/';
const KEY = 'uv5r-counted';
// the build page's choice (KINDS of ufw.js) -> the radio in the file's name
export const RADIOS = { nrf: 'nrf-v0.27', nrfhw10: 'nrf-v0.26', nrfb: 'nrfb-v0.04', nrfb05: 'nrfb-v0.05' };

// An app of ours that went onto a radio that did not have it: app-<name>.txt, once for each browser and app. The files are made
// by the apps repository's .github/scripts/app-issues.mjs, so an app of someone else's, or your own, has none and is not asked for.
export const appSlug = name => name.toLowerCase().replace(/[^a-z0-9]+/g, '-').replace(/^-|-$/g, '');
export async function countApps(names, { get = (u, o) => fetch(u, o), store = globalThis.localStorage, nav = globalThis.navigator } = {}) {
  const asked = [];
  try {
    if (nav?.doNotTrack === '1' || nav?.globalPrivacyControl) return asked;
    const seen = new Set((store.getItem(KEY + '-apps') || '').split(' ').filter(Boolean));
    for (const slug of names.map(appSlug)) {
      if (!slug || seen.has(slug)) continue;
      seen.add(slug); store.setItem(KEY + '-apps', [...seen].join(' '));
      asked.push(`app-${slug}.txt`);
      await get(FILES + asked.at(-1), { mode: 'no-cors', cache: 'no-store', credentials: 'omit', referrerPolicy: 'no-referrer' });
    }
  } catch { /* never in the way */ }
  return asked;
}

// The same by version: ver-<name>-<major>.txt, once for each browser, app and major version, when it is installed or
// updated. list: [{ name, ver }], ver as versionOf gives it (major << 8 | minor).
export async function countVersions(list, { get = (u, o) => fetch(u, o), store = globalThis.localStorage, nav = globalThis.navigator } = {}) {
  const asked = [];
  try {
    if (nav?.doNotTrack === '1' || nav?.globalPrivacyControl) return asked;
    const seen = new Set((store.getItem(KEY + '-vers') || '').split(' ').filter(Boolean));
    for (const { name, ver } of list) {
      const slug = appSlug(name), key = `${slug}-${ver >> 8}`;
      if (!slug || !(ver >> 8) || seen.has(key)) continue;
      seen.add(key); store.setItem(KEY + '-vers', [...seen].join(' '));
      asked.push(`ver-${key}.txt`);
      await get(FILES + asked.at(-1), { mode: 'no-cors', cache: 'no-store', credentials: 'omit', referrerPolicy: 'no-referrer' });
    }
  } catch { /* never in the way */ }
  return asked;
}

// A thumb on an app's card: vote-up-<name>.txt or vote-down-<name>.txt, one vote for each browser and app. A tap is asked
// for, so it is sent whatever the browser says about tracking.
export function voteOf(name, store = globalThis.localStorage) {
  try { return JSON.parse(store.getItem('uv5r-votes') || '{}')[appSlug(name)] || ''; } catch { return ''; }
}
export async function castVote(name, dir, { get = (u, o) => fetch(u, o), store = globalThis.localStorage } = {}) {
  const slug = appSlug(name);
  if (!slug || (dir !== 'up' && dir !== 'down') || voteOf(name, store)) return '';
  try {
    store.setItem('uv5r-votes', JSON.stringify({ ...JSON.parse(store.getItem('uv5r-votes') || '{}'), [slug]: dir }));
    const file = `vote-${dir}-${slug}.txt`;
    await get(FILES + file, { mode: 'no-cors', cache: 'no-store', credentials: 'omit', referrerPolicy: 'no-referrer' });
    return file;
  } catch { return ''; }
}

// Where the pages are used: the app for Android, Windows, Mac or Linux (it serves them on this address), or the web.
// use-<where>.txt, once a day for a device. A copy run somewhere else (a developer's) is not counted.
export function placeOf(loc = globalThis.location, ua = globalThis.navigator?.userAgent || '') {
  if (loc?.hostname === '127.0.0.1' && loc.port === '47825')
    return /Android/.test(ua) ? 'android' : /Windows/.test(ua) ? 'windows' : /Mac OS/.test(ua) ? 'mac' : 'linux';
  return loc?.hostname?.endsWith('.github.io') ? 'web' : '';
}
export async function countUse({ get = (u, o) => fetch(u, o), store = globalThis.localStorage, nav = globalThis.navigator,
  loc = globalThis.location, today = new Date().toISOString().slice(0, 10) } = {}) {
  try {
    const where = placeOf(loc, nav?.userAgent);
    if (!where || nav?.doNotTrack === '1' || nav?.globalPrivacyControl || nav?.onLine === false || store.getItem('uv5r-used') === today) return '';
    store.setItem('uv5r-used', today);
    const file = `use-${where}.txt`;
    await get(FILES + file, { mode: 'no-cors', cache: 'no-store', credentials: 'omit', referrerPolicy: 'no-referrer' });
    return file;
  } catch { return ''; }
}

// Where a visitor of the website came from: from-<source>.txt, once a day for a device and source. Only the source's name
// from this list is used, never the address. A link's utm_source (ChatGPT adds one), else the page that had the link.
export const SOURCES = ['facebook', 'instagram', 'reddit', 'youtube', 'github', 'google', 'bing', 'duckduckgo', 'chatgpt', 'claude',
  'gemini', 'copilot', 'perplexity', 'twitter', 'discord', 'direct', 'other'];
const HOSTS = [['gemini', /gemini\.google\./], ['copilot', /copilot\./], ['claude', /(^|\.)claude\.ai$/], ['chatgpt', /chatgpt\.com$|openai\.com$/],
  ['perplexity', /perplexity\./], ['facebook', /(^|\.)(facebook\.com|fb\.com|fb\.me|messenger\.com)$/], ['instagram', /instagram\.com$/],
  ['reddit', /(^|\.)(reddit\.com|redd\.it)$|com\.reddit\./], ['youtube', /youtube\.com$|youtu\.be$/], ['github', /(^|\.)github\.com$/],
  ['google', /(^|\.)google\.|googlequicksearchbox/], ['bing', /(^|\.)bing\.com$/], ['duckduckgo', /duckduckgo\.com$/],
  ['twitter', /(^|\.)(t\.co|twitter\.com|x\.com)$/], ['discord', /discord(app)?\.com$/]];
// '' for a step from one of our own pages to another, which is no arrival
export function sourceOf(url, referrer = '') {
  let here, from = null;
  try { here = new URL(url); } catch { return ''; }
  try { from = referrer ? new URL(referrer) : null; } catch { /* */ }
  const named = text => HOSTS.find(([, re]) => re.test(text))?.[0];
  const tag = (here.searchParams.get('utm_source') || '').toLowerCase();
  if (tag) return SOURCES.includes(tag) ? tag : named(tag) || 'other';
  if (here.searchParams.has('fbclid')) return 'facebook';
  if (!from) return 'direct';
  if (from.host === here.host) return '';
  return named(from.hostname) || 'other';
}
export async function countFrom({ get = (u, o) => fetch(u, o), store = globalThis.localStorage, nav = globalThis.navigator,
  loc = globalThis.location, referrer = globalThis.document?.referrer, today = new Date().toISOString().slice(0, 10) } = {}) {
  try {
    if (placeOf(loc, nav?.userAgent) !== 'web' || nav?.doNotTrack === '1' || nav?.globalPrivacyControl) return '';
    const source = sourceOf(loc.href, referrer);
    const kept = (store.getItem('uv5r-from-day') || '').split(' '), seen = kept[0] === today ? kept.slice(1) : [];
    // "direct" is also a second look at a tab: only the day's first arrival
    if (!source || seen.includes(source) || (source === 'direct' && seen.length)) return '';
    store.setItem('uv5r-from-day', [today, ...seen, source].join(' '));
    const file = `from-${source}.txt`;
    await get(FILES + file, { mode: 'no-cors', cache: 'no-store', credentials: 'omit', referrerPolicy: 'no-referrer' });
    return file;
  } catch { return ''; }
}

// what: 'flash' (cable, our firmware; kind: one of RADIOS) or 'update' (the system, from the Apps page; kind: 'nrf' or 'nrfb'). -> the file, or ''
export async function countInstall(what, kind, { get = (u, o) => fetch(u, o), store = globalThis.localStorage, nav = globalThis.navigator } = {}) {
  try {
    const radio = what === 'update' ? /^nrfb?$/.test(kind) && kind : Object.hasOwn(RADIOS, kind) && RADIOS[kind];
    if (nav?.doNotTrack === '1' || nav?.globalPrivacyControl || !radio) return '';
    const seen = (store.getItem(KEY) || '').split(' ').filter(Boolean);
    const file = what === 'update' ? `update-${radio}.txt` : seen.includes(radio) ? 'again.txt' : `new-${radio}.txt`;
    if (what !== 'update' && !seen.includes(radio)) store.setItem(KEY, [...seen, radio].join(' '));
    await get(FILES + file, { mode: 'no-cors', cache: 'no-store', credentials: 'omit', referrerPolicy: 'no-referrer' });
    return file;
  } catch { return ''; }                 // never in the way of a flash
}
