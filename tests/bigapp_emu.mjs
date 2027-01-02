// An app over 48 KB (map.h MAP_APP_MAX): installed on the shelf by the page's own path, opened, left, opened again after
// another app, in the built image in the emulator. The app is made here: a large table, pointers into it and into its own
// functions, so a wrong address shows.
//   make ufw ...; node tests/bigapp_emu.mjs   (needs build/site)
import { spawn } from 'node:child_process';
import { mkdirSync, writeFileSync } from 'node:fs';
import { createInterface } from 'node:readline';
import { LineLink } from '../web/lib/remote.js';
import { radioInfo, askRadio, waitMenu, install } from '../web/lib/updater.js';
import { forShelf } from '../web/lib/userapp.js';
import { withApp } from '../web/lib/ownbuild.js';
import { PYTHON, ISA } from './python.mjs';

const TABLE = 52000;
const make = (dir, name, body) => {
  mkdirSync(`build/tmp/bigapps/${dir}`, { recursive: true });
  writeFileSync(`build/tmp/bigapps/${dir}/manifest.json`, JSON.stringify({ name, title: name, version: '1.0', category: 'Tools', description: 'test', source: `${dir}.c` }));
  writeFileSync(`build/tmp/bigapps/${dir}/${dir}.c`, body);
};
// opens only if every byte of the table adds up through the pointers: else it leaves at once
const app = (name, size, first) => `#define APP_VERSION "1.0"
#include "app/userapp.h"
static const uint8_t table[${size}] = { ${first} };
static uint32_t sum(const uint8_t *p, uint32_t n) { uint32_t s = 0; while (n--) s += *(const volatile uint8_t *)p++; return s; }
static uint32_t (*const volatile way)(const uint8_t *, uint32_t) = sum;
static const uint8_t *const volatile ends[2] = { table, table + ${size} };
static void enter(void) {}
static void leave(void) {}
static AppsResult_t key(KEY_Code_t k) { return k == KEY_EXIT ? APPS_EXIT : APPS_STAY; }
static AppsResult_t tick(bool full) {
	(void)full;
	return way(ends[0], (uint32_t)(ends[1] - ends[0])) == 6u ? APPS_STAY : APPS_EXIT;
}
USER_APP("${name}", enter, key, tick, leave, "EXIT");
`;
make('big', 'BIGTEST', app('BIGTEST', TABLE, '1, 2, 3'));
make('small', 'SMALLTEST', app('SMALLTEST', 100, '1, 2, 3'));
process.env.UV5R_APPS = 'build/tmp/bigapps';
const { buildExtra, appCode } = await import('./userbuild.mjs');

let bad = 0;
const check = (ok, what) => { bad += !ok; console.log((ok ? 'ok    ' : 'FAIL  ') + what); return ok; };
class Emu extends LineLink {
  constructor(ext) {
    super();
    this.p = spawn(PYTHON, ['emu/boot_chain.py', '--isa', ISA, '--serve', '--calib', ...(ext ? ['--ext', ext] : [])], { stdio: ['pipe', 'pipe', 'inherit'] });
    createInterface({ input: this.p.stdout }).on('line', l => {
      if (/OUTSIDE/.test(l)) check(false, l);
      else if (l !== '.' && l[0] !== '#') this.gotText(l + '\n');
    });
  }
  async write(b) { const t = new TextDecoder().decode(b).replace(/\r\n/, '\n'); this.p.stdin.write(t + '\n\n' + (t.startsWith('!up state') ? 'KEY 5\n' + '\n'.repeat(30) : '')); }
  cmd(c) { return super.cmd(c, 300000); }
  async state() { return (await this.cmd('state'))[0]; }
  async up() { return Number(/up_ms (\d+)/.exec(await this.state())[1]); }
  async wait(ms) { const t = await this.up(); while (await this.up() - t < ms) for (let i = 0; i < 20; i++) await this.cmd('ping'); }
  async key(k, ms = 70) { await this.cmd(`key ${k} ${ms}`); await this.wait(ms + 150); }
  async home() { for (let i = 0; i < 6 && !(await this.state()).includes('screen MAIN'); i++) await this.key('EXIT'); }
  async rows() { const out = []; for (const s of (await readConf(this)).sections) out.push(...await readSection(this, s.id)); return out; }
  async set(n, what) { const r = (await this.rows()).find(x => x.name === n), o = await readOptions(this, r); check(o.includes(what), `${n} offers ${what}`); await putSetting(this, r.id, o.indexOf(what)); }
  say(l) { this.p.stdin.write(l + '\n'); }
  end() { this.p.stdin.write('QUIT\n'); this.p.kill(); }
}
const { readConf, readSection, readOptions, putSetting } = await import('../web/lib/settings.js');

const big = await buildExtra('big'), small = await buildExtra('small');
check(big.data.length > 0xC000 && big.data.length <= 0xF000, 'the big one is over 48 KB: ' + big.data.length);
let r = new Emu();
const first = await radioInfo(r);
check(first.shelf?.amax === 0xF000 && first.shelf.blen === 0xC000, 'the system says how big: ' + JSON.stringify(first.shelf));
let now = first;
const mods = [[big, 'big'], [small, 'small']].map(([b, n]) => { const m = forShelf(b.data, now, b.name, appCode(n)); now = withApp(now, m); return m; });
await askRadio(r, false, mods.length, 'TEST', []);
check(await waitMenu(r) === 'go', 'MENU on the radio');
const line = r.cmd.bind(r);
r.cmd = async c => c === 'up done' ? [] : line(c);
await install(r, first, null, { system: false, mods });
r.cmd = line;
r.say('EXT build/tmp/bigapp_ext.bin');
await r.cmd('ping');
r.end();
r = new Emu('build/tmp/bigapp_ext.bin');
const have = await radioInfo(r);
check(have.ext.map(m => m.name).sort().join() === 'BIGTEST,SMALLTEST', 'both there: ' + JSON.stringify(have.ext.map(m => [m.name, m.size, m.sectors])));
await r.set('LAMP PRESS', 'BIGTEST');
await r.set('V/M HOLD', 'SMALLTEST');
const open = async (k, ms, name, when) => {
  await r.key(k, ms); await r.wait(2500);
  const s = await r.state();
  check(s.includes('app ' + name), `${when}: ${s}`);
};
// leaving must not restart the radio: the time since start goes on and the main screen is back
const leave = async when => {
  const t = await r.up();
  await r.key('EXIT'); await r.wait(3000);
  const s = await r.state();
  check(s.includes('screen MAIN') && await r.up() > t, `${when}: leaving keeps the radio running: ${s}`);
};
await r.home();
await open('LAMP', 70, 'BIGTEST', 'the big one opens and reads all of itself');
await leave('the big one, first time');
await open('LAMP', 70, 'BIGTEST', 'the big one a second time');
await leave('the big one, from the cache');
await open('VM', 900, 'SMALLTEST', 'a small one after it');
await leave('the small one');
await open('LAMP', 70, 'BIGTEST', 'the big one again');
await leave('the big one after the small one');
r.end();
console.log(bad ? 'bigapp_emu: FAILED ' + bad : 'bigapp_emu: all passed');
process.exit(bad ? 1 : 0);
