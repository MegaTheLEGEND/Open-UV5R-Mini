// The web pages of apps (docs/WEB-APPS.md): for each app of the apps repository with a web/ folder, one self-contained
// page, SITE/webapps/<folder>.html, and SITE/webapps/index.json {apps: {"NAME": {file, title}}}. Run by mksite.py.
//   node web/tools/mkwebapps.mjs APPS SITE
import { existsSync, mkdirSync, readdirSync, readFileSync, writeFileSync } from 'node:fs';
import { stripTypeScriptTypes } from 'node:module';

const [apps, site] = process.argv.slice(2);
// no network and nothing from outside: the page is this one file and its frame's messages
const CSP = "default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; img-src data: blob:; form-action 'none'";
const STYLE = `:root{color-scheme:light dark}body{margin:12px;font:16px system-ui,sans-serif}button,input{font:inherit;padding:6px 10px}`;
// radio.send(text) -> the app's answer lines; radio.onMessage(fn) for what the app says on its own
const BRIDGE = `const radio=(()=>{const waiting=new Map();let next=0,heard=()=>{};
addEventListener('message',e=>{if(e.source!==parent)return;const m=e.data;
if(m.radio==='msg')heard(m.text);else if(m.radio==='reply'){const w=waiting.get(m.id);if(!w)return;waiting.delete(m.id);
m.error?w[1](new Error(m.error)):w[0](m.lines)}});
return{send:text=>new Promise((res,rej)=>{const id=++next;waiting.set(id,[res,rej]);parent.postMessage({radio:'send',id,text},'*')}),
onMessage:fn=>{heard=fn}}})();`;

const read = p => (existsSync(p) ? readFileSync(p, 'utf8') : '');
const out = {};
mkdirSync(`${site}/webapps`, { recursive: true });
for (const d of readdirSync(apps, { withFileTypes: true }).filter(d => d.isDirectory()).map(d => d.name).sort()) {
  const ts = `${apps}/${d}/web/main.ts`;
  if (!existsSync(ts) || !existsSync(`${apps}/${d}/manifest.json`)) continue;
  try {                                    // one app's mistake leaves only its page out
    const man = JSON.parse(readFileSync(`${apps}/${d}/manifest.json`, 'utf8'));
    const js = stripTypeScriptTypes(readFileSync(ts, 'utf8'));
    new Function(js);                      // a syntax error shows here, not on a phone
    const safe = s => s.replace(/<\/(script|style)/gi, '<\\/$1');
    writeFileSync(`${site}/webapps/${d}.html`, `<!doctype html><meta charset="utf-8">
<meta http-equiv="Content-Security-Policy" content="${CSP}">
<meta name="viewport" content="width=device-width, initial-scale=1">
<style>${STYLE}\n${safe(read(`${apps}/${d}/web/style.css`))}</style>
${read(`${apps}/${d}/web/index.html`)}
<script>${BRIDGE}</script>
<script>(()=>{${safe(js)}
})();</script>
`);
    out[man.name] = { file: `${d}.html`, title: man.title || man.name };
  } catch (e) {
    console.log(`webapps: ${d} left out: ${e.message.split('\n')[0]}`);
  }
}
writeFileSync(`${site}/webapps/index.json`, JSON.stringify({ apps: out }));
console.log(`webapps: ${Object.keys(out).length}`);
