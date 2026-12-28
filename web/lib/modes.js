// The modes of apps that a channel keeps (src/store/channels.h bytes 16 and 17: the app's number and which of its modes).
// An app's number is the radio's own: the installer gives a new app a free one (userapp.js shelfId). So a mode goes by the
// app's name here and in backups, and fitModes (cps.js) turns it into the number the connected radio has for it.
// An app that is not in the radio has a number kept for it below, the same one the installer gives it later: a channel
// written before the app is there plays FM, and its mode when the app comes.
const KEPT = { P25: 127, DMR: 126, NXDN: 125, YSF: 124, 'D-STAR': 123, DPMR: 122, M17: 121, PAGER: 120, 'APRS KISS': 119, 'P25-P2': 118 };
const LO = 100, HI = 117;                // the other apps': by their name

// free: id => is it free in this radio? 0: none left
export function keptId(name, free = () => true) {
  let at = KEPT[name];
  if (at && free(at)) return at;
  let h = 0;
  for (const c of name) h = (h * 31 + c.charCodeAt(0)) >>> 0;
  const n = HI - LO + 1;
  for (let i = 0; i < n; i++) if (free(at = LO + (h + i) % n)) return at;
  return 0;
}

// apps: the radio's [{id, name}], null: not known. known: [{app, modes, own}], every app that offers modes; own: its fixed
// number, if it has one; last: the one it had in the radio before it was deleted (the same order as userapp.js shelfId). extra: modes of apps the page does not know (from a file). -> [{id, idx, app, name, have}]
export function modeTable(apps, known, extra = []) {
  const out = [], used = new Set((apps || []).map(a => a.id)), all = known.map(k => ({ ...k }));
  for (const e of extra) {
    if (known.some(k => k.app === e.app)) continue;
    let k = all.find(x => x.app === e.app);
    if (!k) all.push(k = { app: e.app, modes: [] });
    k.modes[e.idx] = e.name;
  }
  for (const k of all) {
    const got = (apps || []).find(a => a.name === k.app), free = id => !used.has(id);
    const id = got ? got.id : k.own && free(k.own) ? k.own : k.last && free(k.last) ? k.last : keptId(k.app, free);
    if (!id) continue;
    used.add(id);
    k.modes.forEach((name, idx) => { if (name) out.push({ id, idx, app: k.app, name, have: !!got }); });
  }
  return out;
}
