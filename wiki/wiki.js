// The wiki's one script: filter the page list as you type, and take a link with Enter.
// Nothing else runs here, so every page reads the same with scripts off.

const q = document.getElementById('q');
if (q) {
  const groups = [...document.querySelectorAll('.nav .group')];
  const items = [...document.querySelectorAll('.nav li')];
  const all = items.map(li => [li, li.textContent.toLowerCase()]);

  const filter = () => {
    const s = q.value.trim().toLowerCase();
    for (const [li, text] of all) li.hidden = !!s && !text.includes(s);
    for (const g of groups) {
      let n = g.nextElementSibling;
      let any = false;
      while (n && n.tagName === 'UL') {
        any = any || [...n.children].some(li => !li.hidden);
        n = n.nextElementSibling;
      }
      g.hidden = !any;
    }
    const first = items.find(li => !li.hidden);
    q.dataset.first = first ? first.querySelector('a').getAttribute('href') : '';
  };

  q.addEventListener('input', filter);
  q.addEventListener('keydown', e => {
    if (e.key === 'Enter' && q.dataset.first) location.href = q.dataset.first;
    if (e.key === 'Escape') { q.value = ''; filter(); }
  });
  addEventListener('keydown', e => {
    if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === 'k') { e.preventDefault(); q.focus(); q.select(); }
  });
}

// the version menu: each choice is the same page in another version
document.getElementById('ver')?.addEventListener('change', e => { location.href = e.target.value; });

// a switch between alternatives (the flash map of each kind of radio); the choice is kept for the other versions
for (const box of document.querySelectorAll('.tabs')) {
  const parts = [...box.children];
  const bar = document.createElement('div');
  bar.className = 'tab-bar';
  bar.setAttribute('role', 'group');
  bar.setAttribute('aria-label', 'Kind of radio');
  const show = name => {
    for (const p of parts) p.hidden = p.dataset.tab !== name;
    for (const b of bar.children) b.setAttribute('aria-pressed', String(b.textContent === name));
  };
  for (const p of parts) {
    const b = document.createElement('button');
    b.type = 'button';
    b.textContent = p.dataset.tab;
    b.addEventListener('click', () => { show(b.textContent); try { localStorage.setItem('wikiTab', b.textContent); } catch {} });
    bar.append(b);
  }
  box.prepend(bar);
  box.classList.add('on');
  let kept = null;
  try { kept = localStorage.getItem('wikiTab'); } catch {}
  show(parts.some(p => p.dataset.tab === kept) ? kept : parts[0].dataset.tab);
}

// The maker of a README button (make-apps): a repository in, the HTML for the README out.
const gen = document.getElementById('gen');
if (gen) {
  const SITE = 'https://megathelegend.github.io/Open-UV5R-Mini/';
  const get = id => document.getElementById(id);
  // "owner/repo" or a GitHub link, also to one folder of one branch -> what remote.html?add= takes, or ''
  const repoOf = text => {
    const t = text.trim().replace(/^(?:https?:\/\/)?(?:www\.)?github\.com\//i, '').replace(/[?#].*$/, '').replace(/\/+$/, '');
    const m = /^([A-Za-z0-9][A-Za-z0-9-]{0,38})\/([\w.-]{1,100}?)(?:\.git)?((?:\/tree\/[\w.-]+(?:\/[\w.-]+)*)?)$/.exec(t);
    if (!m || /^\.\.?$/.test(m[2]) || m[3].split('/').includes('..')) return '';
    return `${m[1]}/${m[2]}${m[3]}`;
  };
  const make = () => {
    const text = get('gen-repo').value, repo = repoOf(text);
    get('gen-out').hidden = !repo;
    get('gen-msg').textContent = !repo && text.trim() ? 'Type it as owner/repository, or paste its GitHub link.' : '';
    get('gen-copy').textContent = 'Copy';
    if (!repo) return;
    const link = `${SITE}remote.html?add=${repo}`;
    get('gen-try').href = link;
    get('gen-pic').src = `${SITE}img/add-apps-dark.svg`;
    get('gen-code').value = [
      `<a href="${link}">`,
      '  <picture>',
      `    <source media="(prefers-color-scheme: dark)" srcset="${SITE}img/add-apps-dark.svg">`,
      `    <img alt="Add app repository to Open UV-5R Mini" src="${SITE}img/add-apps-light.svg" width="270" height="66">`,
      '  </picture>',
      '</a>'].join('\n');
  };
  get('gen-repo').addEventListener('input', make);
  get('gen-copy').addEventListener('click', async () => {
    try { await navigator.clipboard.writeText(get('gen-code').value); get('gen-copy').textContent = 'Copied'; }
    catch { get('gen-code').select(); }
  });
  gen.hidden = false;
  make();
}
