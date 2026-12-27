// The panel follows the backlight (app.c lcd_follow, ST7735S_Hold): with the backlight off no bytes go to the LCD, the remote
// control's text (the `screen` command) still follows what is drawn, and a key lights the screen again with everything drawn
// whole. The built image in the emulator, with the display drawn. Needs `make ufw` first.
//   node tests/dark_emu.mjs
import { spawn } from 'node:child_process';
import { createInterface } from 'node:readline';
import { LineLink } from '../web/lib/remote.js';
import { readConf, readSection, putSetting } from '../web/lib/settings.js';
import { PYTHON, ISA } from './python.mjs';

let bad = 0;
const check = (ok, what) => { bad += !ok; console.log((ok ? 'ok    ' : 'FAIL  ') + what); };

class Emu extends LineLink {
  constructor() {
    super();
    this.p = spawn(PYTHON, ['emu/boot_chain.py', '--isa', ISA, '--serve', '--lcd'], { stdio: ['pipe', 'pipe', 'inherit'] });
    createInterface({ input: this.p.stdout }).on('line', l => {
      if (l.startsWith('#lcd ')) { const x = l.split(' ')[2]; if (x !== 'same') this.lcd = x; }
      else if (l !== '.' && l[0] !== '#') this.gotText(l + '\n');
    });
  }
  async write(b) { this.p.stdin.write(new TextDecoder().decode(b).replace(/\r\n/, '\n') + '\n\n'); }
  cmd(c) { return super.cmd(c, 300000); }
  async state() { return (await this.cmd('state'))[0]; }
  async up() { return Number(/up_ms (\d+)/.exec(await this.state())[1]); }
  async idle(n) { for (let i = 0; i < n; i++) await this.cmd('ping'); }
  async wait(ms) { const t = await this.up(); while (await this.up() - t < ms) await this.idle(10); }
  async row(name) {
    for (const s of (await readConf(this)).sections) for (const x of await readSection(this, s.id)) if (x.name === name) return x;
  }
  async set(name, k) { return (await putSetting(this, (await this.row(name)).id, k)).value; }
  // the panel's rows only: the status bar and the bottom line change by themselves
  async shot() {
    await this.wait(600);
    this.lcd = undefined;
    this.p.stdin.write('LCD\n');
    await this.idle(3);
    if (this.lcd) this.last = this.lcd;
    return this.last.slice(13 * 128 * 4, 112 * 128 * 4);
  }
  // what the radio says is on its screen, the middle rows
  async text() { return (await this.cmd('screen')).filter(l => /^\d+/.test(l) && Number(/^\d+/.exec(l)[0]) >= 13 && Number(/^\d+/.exec(l)[0]) < 70).join('|'); }
  async key(k) { await this.cmd(`key ${k} 70`); await this.wait(500); }
  end() { this.p.stdin.write('QUIT\n'); this.p.kill(); }
}

const r = new Emu();
await r.cmd('ping');
check(await r.set('WATCH MODE', 2) === 'DUAL WATCH', 'DUAL WATCH');
const lit = await r.shot();
const litText = await r.text();
check(await r.set('WATCH MODE', 0) === 'SINGLE VFO', 'SINGLE VFO, lit');
const litOne = await r.shot();
const litOneText = await r.text();
check(litOne !== lit && litOneText !== litText, 'the two modes look different on the panel and in the text');
check(await r.set('WATCH MODE', 2) === 'DUAL WATCH', 'DUAL WATCH again');
check(await r.shot() === lit, 'drawn again: the same panel as before');

check(await r.set('BACKLIGHT', 1) === '5S', 'BACKLIGHT 5S');
await r.wait(9000);                     // 5 s, the fade, a margin
const dark0 = await r.shot();
check(dark0 === lit, 'dark: the panel still holds the last picture');

// something is drawn while it is dark
check(await r.set('WATCH MODE', 0) === 'SINGLE VFO', 'SINGLE VFO, dark');
await r.wait(1500);
const dark1 = await r.shot();
const darkText = await r.text();
check(dark1 === lit, 'dark: nothing was sent to the panel');
check(darkText === litOneText, 'dark: the remote control\'s text shows the new screen' + (darkText === litOneText ? '' : '\n  dark: ' + darkText + '\n  lit:  ' + litOneText));
await r.wait(8000);                     // the panel itself goes to sleep after a while
check(await r.shot() === lit, 'dark for long: still nothing sent');

await r.key('EXIT');                    // a key: the light and the screen come back, drawn whole
await r.wait(1500);
check(await r.shot() === litOne, 'a key: the whole screen is drawn again');
{ const t = await r.text(); check(t === litOneText, 'and the text is the same' + (t === litOneText ? '' : '\n  now:  ' + t + '\n  lit:  ' + litOneText)); }
r.end();
console.log(bad ? bad + ' FAILED' : 'ALL OK');
process.exitCode = bad ? 1 : 0;
