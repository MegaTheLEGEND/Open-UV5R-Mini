// With a system update, an update of an app that is on the shelf waits for the new system (web/lib/updater.js holdBack).
//   node tests/holdback_host.mjs
import { holdBack } from '../web/lib/updater.js';

let bad = 0;
const check = (ok, what) => { bad += !ok; console.log((ok ? 'ok    ' : 'FAIL  ') + what); };
const have = { ext: [{ id: 5 }] };
const mods = [{ id: 5, ext: true }, { id: 6, ext: true }, { id: 7, ext: false }];
const ids = l => l.map(m => m.id).join();

const old = holdBack(have, mods, { time: 1797500000 });
check(ids(old.held) === '5' && ids(old.now) === '6,7', 'an older system: only the app that is on the shelf already waits');
check(ids(holdBack(have, mods, null).held) === '5', 'a build the site cannot name: it waits');
const now = holdBack(have, mods, { time: 1798200000 });
check(!now.held.length && ids(now.now) === '5,6,7', 'a system that keeps the data: everything goes at once');
process.exit(bad ? 1 : 0);
