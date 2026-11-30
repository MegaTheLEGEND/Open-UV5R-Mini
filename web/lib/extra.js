// The extra apps (web/extra/*.c): ours, built on the page for the connected radio as people's own are, because the radio's places are
// taken by the standard ones. tests/userapp_host.mjs checks that the list is complete.
import { nameOf, versionOf } from './userapp.js';
import { aboutOf } from './repos.js';

export const EXTRA = ['glass', 'level', 'sat', 'mdcid', 'tonecall', 'calc', 'metronome', 'mines', 'bitchat', 'aestext'];
export async function loadExtra(get = u => fetch(u)) {
  return Promise.all(EXTRA.map(async n => {
    const r = await get(`extra/${n}.c`);
    if (!r.ok) throw new Error(`extra/${n}.c: ${r.status}`);
    const code = (await r.text()).replace(/\r/g, ''), name = nameOf(code);
    return { name, ver: versionOf(code), about: aboutOf(code, name), path: '', code };
  }));
}
