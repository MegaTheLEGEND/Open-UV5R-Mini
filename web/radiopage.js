// The Radio tab of remote.html: the home list, its pages (#radio/firmware, #radio/set-channel and so on) and the search over
// the radio's settings. tools.js draws the settings and says what there is with a 'settings' event; this only shows and hides.
const $ = id => document.getElementById(id);
const TITLES = { firmware: 'Firmware', picture: 'Power-on picture', fonts: 'Fonts', findhub: 'Find Hub key',
  sources: 'App sources', help: 'Help and about' };
let sub = '', groups = [];

function draw() {
  const key = sub.startsWith('set-') ? sub.slice(4) : '', q = sub ? '' : $('r-q').value.trim().toLowerCase();
  $('r-title').textContent = key ? groups.find(g => g.key === key)?.title || 'Settings' : TITLES[sub] || 'Radio';
  $('r-back').hidden = !sub;
  $('r-search').hidden = !!sub;
  $('r-home').hidden = $('r-menu').hidden = !!(sub || q);
  $('r-set').hidden = !(key || q);
  let hits = 0;
  for (const g of $('s-rows').children) {
    let any = false;
    for (const row of g.querySelectorAll('.set')) {
      row.hidden = !!q && !row.querySelector('.set-name').textContent.toLowerCase().includes(q);
      any ||= !row.hidden;
    }
    g.hidden = key ? g.id !== 'sec-' + key : !any;
    hits += !g.hidden;
  }
  $('r-nohit').hidden = !q || hits > 0;
  for (const p of document.querySelectorAll('#p-radio .rpage')) p.hidden = p.dataset.page !== sub;
}

export function show(s) { sub = s; draw(); }

$('r-q').addEventListener('input', draw);
document.addEventListener('settings', e => {
  groups = e.detail;
  $('r-groups').replaceChildren(...groups.map(g => {
    const a = document.createElement('a'), b = document.createElement('b'), s = document.createElement('span');
    a.className = 'ritem'; a.href = '#radio/set-' + g.key;
    b.textContent = g.title; s.textContent = g.names.slice(0, 4).join(', ');
    a.append(b, s);
    return a;
  }));
  draw();
});
