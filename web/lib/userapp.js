// Apps of people's own: one C file, built against a version's sources with the same steps as the site's apps, linked for a place
// that is free in the radio it goes into (docs/MAKE-APPS.md). Used by make.js and, in Node, tests/userapp_host.mjs.
import { makePlan, BUILTINS } from './plan.js';
import { MODULES, MODULES_END, UNIT, crc32, moduleAt } from './patch.js';
import { modulesOfVersion } from './appinfo.js';

export const SRC = 'src/user/app.c', HEADER = 'src/app/userapp.h';
export const ID_MIN = 30, ID_MAX = 39;              // the ids of people's own apps: the site's are below (BUTTON MAP ends at 39)
export const MAX_SIZE = 0x4000;                     // what a radio takes in one go (SCRATCH_LEN)
const RAM = 0x2A900, RAM_LEN = 1536;                // the RAM apps share, cleared when one opens

// the radio's flash an app of `size` bytes takes, in units
export const unitsOf = size => size <= UNIT ? 1 : 2 * Math.ceil(size / (2 * UNIT));

// "#define APP_VERSION "1.2"" -> 0x0102
export function versionOf(code) {
  const m = /^[ \t]*#[ \t]*define[ \t]+APP_VERSION[ \t]+"?(\d{1,3})\.(\d{1,3})"?/m.exec(code);
  if (!m) return 0x0100;
  if (+m[1] > 255 || +m[2] > 255 || !(+m[1] || +m[2])) throw new Error('APP_VERSION: from 0.1 to 255.255');
  return +m[1] << 8 | +m[2];
}
// USER_APP("NAME", ...): its name, or ''
export const nameOf = code => /\bUSER_APP(?:_RX)?\s*\(\s*"([^"\n]{0,24})"/.exec(code.replace(/\/\*[\s\S]*?\*\/|\/\/[^\n]*/g, ''))?.[1] || '';

// #define APP_NEEDS "NAME": a system function an older system may not have. false: these sources don't have it
export function hasNeeds(files, code) {
  const m = /^[ 	]*#[ 	]*define[ 	]+APP_NEEDS[ 	]+"(\w+)"/m.exec(code), t = files['src/module/api.S'] || '';
  return !m || t.split(/[^A-Za-z0-9_]/).includes(m[1]);
}

// #define APP_WARN "...": shown on the app's card, or ''
export const warnOf = code => /^[ \t]*#[ \t]*define[ \t]+APP_WARN[ \t]+"([^"\n]{1,120})"/m.exec(code)?.[1] || '';

// What to run: the WEATHER app's own compile and link, with another file and another place.
export function planUser(files) {
  const plan = makePlan(files, {}, 'user');
  const one = plan.compile.find(j => j.src === 'src/app/weather.c');
  const ld = plan.after.find(s => s.tool === 'ld.lld' && s.args.includes('--defsym=APP_DEF=APP_WEATHER'));
  if (!one || !ld) throw new Error('this version can\'t build single apps');
  const obj = 'build/user/app.o';
  const job = { src: SRC, obj, args: one.args.map(a => a === one.src ? SRC : a === one.obj ? obj : a) };
  const step = (at, units, id, ver) => {
    const set = { APP_DEF: 'APP_USER', APP_AT: '0x' + at.toString(16), APP_UNITS: units, APP_RAM: '0x' + RAM.toString(16), APP_RAM_LEN: RAM_LEN,
      APP_ID: id, APP_FLAGS: 4, APP_VER: ver };
    const args = ld.args.filter(a => !a.startsWith('--defsym=') && a !== one.obj);
    const o = args.indexOf('-o');
    args.splice(o, 2, ...Object.entries(set).map(([k, v]) => `--defsym=${k}=${v}`), obj, BUILTINS, '-o', 'build/user/app.elf');
    return { after: [{ tool: 'ld.lld', args }, { tool: 'llvm-objcopy', args: ['-O', 'binary', 'build/user/app.elf', 'build/user/app.bin'] }], output: 'build/user/app.bin' };
  };
  return { job, step };
}

// The places of the site's apps, which people's own should leave free if they can: [{at, units, id, off}]; off: left out of
// a build unless asked for
export function siteSlots(files) {
  const out = [], known = modulesOfVersion(files), t = files['src/module/modules.mk'] || '';
  const off = new Set([...(files['features.mk'] || '').matchAll(/^(ENABLE_APP_\w+)\s*\?=\s*0/gm)].map(m => known[m[1]]?.id));
  for (const m of t.matchAll(/APP_AT=0x([0-9A-Fa-f]+).*?APP_UNITS=(\d+).*?APP_ID=(\d+)/g)) out.push({ at: parseInt(m[1], 16), units: +m[2], id: +m[3], off: off.has(+m[3]) });
  return Object.keys(known).length ? out : [];
}

// Where an app of `units` goes in a radio (mods: radioInfo's; null: no radio). Its old place if it was there before and still
// fits; a place no app of the site wants; then one only an app that is off by default wants; then any free one. null: no room.
export function place(mods, units, slots, old = null) {
  const n = (MODULES_END - MODULES) / UNIT, taken = new Array(n).fill(false), wanted = new Array(n).fill(false), likely = new Array(n).fill(false);
  const mark = (a, at, k) => { for (let i = 0; i < k; i++) a[(at - MODULES) / UNIT + i] = true; };
  for (const m of mods || []) if (m !== old) mark(taken, m.at, unitsOf(m.size));
  for (const s of slots) { mark(wanted, s.at, s.units); if (!s.off) mark(likely, s.at, s.units); }
  const free = (u, what) => { for (let i = u; i < u + units; i++) if (i >= n || taken[i] || what?.[i]) return false; return true; };
  const step = units > 1 ? 2 : 1;                     // whole flash sectors
  if (old) { const u = (old.at - MODULES) / UNIT; if (u % step === 0 && free(u, null)) return old.at; }
  for (const what of [wanted, likely, null]) for (let u = 0; u + units <= n; u += step) if (free(u, what)) return MODULES + u * UNIT;
  return null;
}

// What to delete so that there is room: the fewest apps, then the smallest, that leave a place: [names], null: nothing helps
export function makeRoom(mods, units) {
  const n = (MODULES_END - MODULES) / UNIT, step = units > 1 ? 2 : 1;
  let best = null;
  for (let u = 0; u + units <= n; u += step) {
    const at = MODULES + u * UNIT, hit = mods.filter(m => m.at < at + units * UNIT && at < m.at + unitsOf(m.size) * UNIT);
    const cost = hit.length * 1e6 + hit.reduce((a, m) => a + m.size, 0);
    if (!best || cost < best.cost) best = { cost, names: hit.map(m => m.name) };
  }
  return best?.names || null;
}

// its id: the one it has in the radio, else the first free one
export function pickId(mods, name) {
  const old = (mods || []).find(m => m.id >= ID_MIN && m.id <= ID_MAX && m.name === name) || null;
  if (old) return { id: old.id, old };
  for (let id = ID_MIN; id <= ID_MAX; id++) if (!(mods || []).some(m => m.id === id)) return { id, old: null };
  throw new Error(`the radio has ${ID_MAX - ID_MIN + 1} apps of people's own already: delete one`);
}

// Looks at a built one as the radio will. -> the module {at, id, size, crc, api, ver, name, data}
export function checkApp(bin, at, id, units) {
  const m = moduleAt(bin, at, at);
  if (!m || m.at !== at || m.id !== id || m.size !== bin.length || m.size > units * UNIT || m.crc !== crc32(bin)) throw new Error('the built app is not right');
  if (!/^[\x20-\x60\x7b-\x7e]{1,12}$/.test(m.name) || m.name !== m.name.trim()) throw new Error(`the name "${m.name}": 1 to 12 characters, capitals and digits`);
  return { ...m, room: units * UNIT };
}

// build: async (job) -> {code, log, obj}; link: async (plan, objs) -> {code, log, bin}. mods: the radio's apps or null.
export async function buildUser({ files, code, mods = null, taken = [], compile, link, log = () => {} }) {
  const name = nameOf(code), ver = versionOf(code);
  if (!name) throw new Error('USER_APP("NAME", enter, key, tick, leave, "HELP"); is missing at the end');
  if (!hasNeeds(files, code)) throw new Error(`${name} needs a newer system: update the radio first (Update everything, above)`);
  if (taken.includes(name)) throw new Error(`there is an app called ${name} already: choose another name`);
  if (mods?.some(m => m.name === name && m.id < ID_MIN)) throw new Error(`the radio has an older ${name} of another kind: delete that one first`);
  const { job, step } = planUser(files);
  const c = await compile(job);
  for (const l of c.log) log(l);
  if (c.code || !c.obj) throw new Error('the compiler found mistakes');
  const objs = { [job.obj]: c.obj }, { id, old } = pickId(mods, name), slots = siteSlots(files);
  const run = async (at, units) => {
    const r = await link(step(at, units, id, ver), objs);
    if (r.code || !r.bin) {
      for (const l of r.log) log(explain(l));
      throw new Error('the app could not be put together');
    }
    return r.bin;
  };
  // once for its size, in a place that has room for the biggest, then where it goes
  const size = (await run(0x1E39000, MAX_SIZE / UNIT)).length;
  if (size > MAX_SIZE) throw new Error(`the app has ${size} bytes: at most ${MAX_SIZE}`);
  const units = unitsOf(size), at = place(mods, units, slots, old);
  if (at === null) throw new Error(`no room for ${name}, it takes ${units * UNIT / 1024} KB in one piece: delete ${makeRoom(mods || [], units)?.join(' and ') || 'an app'} first`);
  const m = checkApp(await run(at, units), at, id, units);
  const over = slots.filter(s => s.at < at + units * UNIT && at < s.at + s.units * UNIT);
  return { ...m, over };
}

// the linker's words for what people do most
function explain(l) {
  const u = /undefined symbol: (\S+)/.exec(l);
  if (u) return `${u[1]}: apps can't use this one. The ones they can are in src/module/modules.def.`;
  if (l.includes('more RAM')) return 'error: too many variables: apps have 1536 bytes of RAM together.';
  if (l.includes('bigger than its units')) return 'error: the app is too big (16 KB at most).';
  return l;
}

// the compiler's complaints about the app's own file: [{line, col, kind, text}]
export function complaints(lines) {
  const out = [];
  for (const l of lines) {
    const m = /^(?:\/)?src\/user\/app\.c:(\d+):(\d+): (?:fatal )?(error|warning): (.*)$/.exec(l);
    if (m) out.push({ line: +m[1], col: +m[2], kind: m[3], text: m[4] });
  }
  return out;
}
