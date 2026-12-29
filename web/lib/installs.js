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
