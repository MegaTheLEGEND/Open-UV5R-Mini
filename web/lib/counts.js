// The numbers GitHub counts: the downloads of the tally files of the apps repository's release "installs"
// (lib/installs.js) and of the remote app's release files.
import { REPO } from './getapp.js';
import { t } from './i18n.js';

const get = async path => {
  const r = await fetch('https://api.github.com/repos/' + path, { headers: { Accept: 'application/vnd.github+json' } });
  if (!r.ok) throw new Error(r.status);
  return r.json();
};
const KINDS = [['Android', /\.apk$/], ['Windows', /\.exe$/], ['Mac', /\.dmg$/], ['Linux', /\.(AppImage|deb)$/]];
const RADIO = { 'nrf-v0.26': t('NRF, stock V0.26'), 'nrf-v0.27': t('NRF, stock V0.27'), 'nrfb-v0.04': t('NRFB, stock V0.04'), 'nrfb-v0.05': t('NRFB, stock V0.05') };

const PLACES = { web: t('Website'), android: t('Android app'), windows: t('Windows app'), mac: t('Mac app'), linux: t('Linux app') };

const FROM = { facebook: 'Facebook', instagram: 'Instagram', reddit: 'Reddit', youtube: 'YouTube', github: 'GitHub', google: 'Google', bing: 'Bing',
  duckduckgo: 'DuckDuckGo', chatgpt: 'ChatGPT', claude: 'Claude', gemini: 'Gemini', copilot: 'Copilot', perplexity: 'Perplexity', twitter: t('X (Twitter)'),
  discord: 'Discord', direct: t('Typed or bookmarked'), other: t('Somewhere else') };

// the files of the release "installs" -> the numbers. byApp is by the file's name (lib/installs.js appSlug)
export function tally(assets) {
  const c = { flashed: 0, updated: 0, apps: 0, radios: {}, byApp: {}, byVer: {}, up: {}, down: {}, use: {}, from: {} };
  for (const a of assets) {
    const n = a.download_count, name = a.name.replace(/\.txt$/, '');
    if (name.startsWith('new-')) { c.flashed += n; c.radios[RADIO[name.slice(4)] || name.slice(4)] = n; }
    else if (name.startsWith('update-')) c.updated += n;
    else if (name.startsWith('app-')) { c.apps += n; c.byApp[name.slice(4)] = n; }
    else if (name.startsWith('ver-')) { const m = /^ver-(.+)-(\d+)$/.exec(name); if (m) (c.byVer[m[2]] ||= {})[m[1]] = n; }
    else if (name.startsWith('use-')) c.use[PLACES[name.slice(4)] || name.slice(4)] = n;
    else if (name.startsWith('from-')) c.from[FROM[name.slice(5)] || name.slice(5)] = n;
    else if (name.startsWith('vote-up-')) c.up[name.slice(8)] = n;
    else if (name.startsWith('vote-down-')) c.down[name.slice(10)] = n;
  }
  return c;
}

export async function counts() {
  const [installs, releases] = await Promise.allSettled([
    get('MegaTheLEGEND/UV-5R-Mini-Apps/releases/tags/installs'), get(REPO + '/releases?per_page=100')]);
  const c = tally(installs.value?.assets || []), files = (releases.value || []).flatMap(r => r.assets);
  c.platforms = Object.fromEntries(KINDS.map(([k, re]) => [k, files.filter(a => re.test(a.name)).reduce((n, a) => n + a.download_count, 0)]));
  c.downloads = Object.values(c.platforms).reduce((a, b) => a + b, 0);
  c.failed = installs.status === 'rejected' || releases.status === 'rejected';
  return c;
}
