import { readFileSync, writeFileSync, mkdtempSync } from 'node:fs';
import { gunzipSync } from 'node:zlib';
import { execSync } from 'node:child_process';
import { tmpdir } from 'node:os'; import { join } from 'node:path';
import { buildApp } from '../web/tools/nodebuild.mjs';
import { checkout } from './userbuild.mjs';
const site = 'tests/tmp_stage';
const head = checkout(), mid = checkout();
// the commit before, its sources, from git
for (const p of ['src/app/userapp.h']) mid[p] = execSync(`git show HEAD~1:${p}`, { encoding: 'utf8' }).replace(/\r/g, '');
const code = readFileSync(process.env.APP_FILE, 'utf8');
const m = await buildApp(site, head, code);
writeFileSync('build/tmp/stage_mod.bin', m.data);
console.log('stage module', m.data.length, 'bytes at', m.at.toString(16), 'id', m.id, 'flags', m.flags, 'units', Math.ceil(m.data.length / 0x800));
