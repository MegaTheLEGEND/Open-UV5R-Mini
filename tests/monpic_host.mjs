// The page's side of tests/monpic_host.py: the lines in, the picture compared.
import { readFileSync } from 'node:fs';
import { Picture } from '../web/lib/remote.js';
const l = readFileSync(0, 'utf8').split(/\r?\n/);
const at = l.indexOf('want'), p = new Picture();
p.feed(l.slice(0, at));
let bad = 0;
for (let y = 0; y < 128; y++) for (let x = 0; x < 128; x++)
  if (p.pixel(x, y) !== parseInt(l[at + 1 + y].slice(4 * x, 4 * x + 4), 16)) bad++;
console.log(bad ? `FAIL: ${bad} pixels differ` : `monpic_host: all passed (${l.slice(0, at).join('\n').length} bytes for 21 pictures)`);
process.exit(bad ? 1 : 0);
