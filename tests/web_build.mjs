// Node half of tests/web_build_host.py: build firmware.bin with the site's WebAssembly toolchain, as the page does.
// usage: node tests/web_build.mjs SITE_DIR SHA SWITCHES_JSON FW_BUILD OUT_BIN [all|nrfb]  (SHA: one of the site's versions/)
import { writeFileSync } from 'node:fs';
import { build } from '../web/tools/nodebuild.mjs';

const [site, sha, swJson, fwBuild, out, goal = 'all'] = process.argv.slice(2);
try {
  writeFileSync(out, await build(site, sha, JSON.parse(swJson), fwBuild, goal));
} catch (e) {
  console.log(e.message);
  process.exit(1);
}
