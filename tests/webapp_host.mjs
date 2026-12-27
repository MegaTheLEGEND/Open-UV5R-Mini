// Apps' web pages (docs/WEB-APPS.md): web/lib/webapp.js, and web/tools/mkwebapps.mjs on a made-up apps folder.
//   node tests/webapp_host.mjs
import { execFileSync } from 'node:child_process';
import { mkdirSync, mkdtempSync, readFileSync, writeFileSync, existsSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { openApp, radioName, sendable } from '../web/lib/webapp.js';

let bad = 0;
const check = (ok, what) => { bad += !ok; console.log((ok ? 'ok    ' : 'FAIL  ') + what); };

check(openApp(['state screen APP app WEB_DEMO ch 0']) === 'WEB_DEMO' && openApp(['state screen MAIN ch 0']) === '', 'the open app from !state');
check(radioName('NIGHT VISION') === 'NIGHT_VISION', 'spaces as the radio writes them');
check(sendable('hello 1') && !sendable('a\nkey MENU') && !sendable('a\rb') && !sendable('x'.repeat(181)) && !sendable(5) && !sendable('é'),
  'only one short plain line can be sent');

const apps = mkdtempSync(join(tmpdir(), 'webapps-')), site = mkdtempSync(join(tmpdir(), 'site-'));
for (const [dir, ts] of [['good', 'const n: number = 1; radio.send("x</script>" + n);'], ['bad', 'const = ;'], ['plain', null]]) {
  mkdirSync(join(apps, dir, ...(ts ? ['web'] : [])), { recursive: true });
  writeFileSync(join(apps, dir, 'manifest.json'), JSON.stringify({ name: dir.toUpperCase() }));
  if (ts) writeFileSync(join(apps, dir, 'web', 'main.ts'), ts);
}
execFileSync(process.execPath, ['web/tools/mkwebapps.mjs', apps, site], { stdio: ['ignore', 'pipe', 'pipe'] });
const index = JSON.parse(readFileSync(join(site, 'webapps', 'index.json'), 'utf8')).apps;
check(Object.keys(index).join() === 'GOOD' && !existsSync(join(site, 'webapps', 'bad.html')), 'a broken page is left out, the others are made');
const html = readFileSync(join(site, 'webapps', 'good.html'), 'utf8');
check(html.includes("default-src 'none'") && html.includes("form-action 'none'") && !html.includes(': number') && html.includes('x<\\/script>'), 'types stripped, no network, no early end of the script');
process.exit(bad ? 1 : 0);
