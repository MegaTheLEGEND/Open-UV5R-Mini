// node tests/fontpack_host.mjs: web/lib/fontpack.js and the pure part of web/lib/fontconv.js, without a browser.
//   node tests/fontpack_host.mjs                 the checks
//   node tests/fontpack_host.mjs --write DIR     the checks, then a known font into DIR (tests/fontpack_c_host.py
//                                                puts it in the radio's code and compares)
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { packFont, parseFont, parseFontHeader, glyphsFromAlpha, SLOT_BYTES, GLYPH_COUNT, crc16 } from '../web/lib/fontpack.js';

let bad = 0;
const check = (ok, what) => { bad += !ok; console.log((ok ? 'ok    ' : 'FAIL  ') + what); };
const hex = b => Buffer.from(b).toString('hex');

// ---- a known tiny font: 1 column, 2 rows, the name T, 'A' its top pixel and '?' its bottom one
const TINY = (() => {
  const glyphs = Array.from({ length: GLYPH_COUNT }, () => new Uint8Array(1));
  glyphs[0x41 - 0x20] = Uint8Array.of(0b01);           // 'A': the top row
  glyphs[0x3f - 0x20] = Uint8Array.of(0b10);           // '?': the second row
  return { width: 1, height: 2, name: 'T', glyphs };
})();

// Every byte of it, written out: the header with its CRC at 0x1e 0x1f, 64 glyph bytes, then blank flash.
const TINY_HEAD =
  '464e54310102200040000100000054000000000000000000000000000000dab1' +   // FNT1, 1 x 2, 0x20, 64, 1, name T
  '00'.repeat(31) + '02' + '00' + '01' + '00'.repeat(30);               // '?' at 31, 'A' at 33, the rest empty
const TINY_BYTES = TINY_HEAD + 'ff'.repeat(SLOT_BYTES - TINY_HEAD.length / 2);
check(hex(packFont(TINY)) === TINY_BYTES, 'packFont: a known tiny font, every byte as written out here');
check(packFont(TINY).length === SLOT_BYTES, 'packFont: 2048 bytes');
check(packFont(TINY).subarray(11, 14).every(x => x === 0), 'packFont: the three bytes before the name are zero');
check(packFont(TINY)[SLOT_BYTES - 1] === 0xff, 'packFont: the rest of the slot is 0xFF, as blank flash is');

// ---- the round trip
{
  const f = parseFont(packFont(TINY));
  check(f.ok && f.width === 1 && f.height === 2 && f.name === 'T' && f.bpc === 1, 'parseFont: the header back');
  check(f.ok && f.glyphs.length === GLYPH_COUNT && hex(f.glyphs[0x41 - 0x20]) === '01' && hex(f.glyphs[0x3f - 0x20]) === '02',
    'parseFont: the glyphs back, in their order');
  const big = Array.from({ length: GLYPH_COUNT }, (_, g) => Uint8Array.from({ length: 9 * 2 }, (_, i) => (g * 37 + i * 11) & 0xff));
  const g = parseFont(packFont({ width: 9, height: 9, name: 'NINE BY NINE', glyphs: big }));
  check(g.ok && g.bpc === 2 && g.width === 9 && g.height === 9, 'parseFont: 9 columns of 2 bytes, 9 rows');
  check(g.ok && g.glyphs.every((one, i) => hex(one) === hex(big[i])), 'a two-byte column font: every glyph byte back');
}

// ---- every way a slot is wrong
const bad1 = () => packFont(TINY);
const cases = [
  ['the magic', b => { b[0] = 0x58; }],
  ['the width, 0', b => { b[4] = 0; }],
  ['the width, 16', b => { b[4] = 16; }],
  ['the height, 0', b => { b[5] = 0; }],
  ['the height, 15', b => { b[5] = 15; }],
  ['the first character', b => { b[6] = 0x21; }],
  ['the count', b => { b[8] = 63; }],
  ['the bytes per column', b => { b[10] = 2; }],
  ['a byte before the name', b => { b[12] = 1; }],
  ['an unprintable name', b => { b[14] = 0x01; }],
  ['a name with no zero at its end', b => { b.set(Buffer.from('ABCDEFGHIJKLMNOP'), 14); }],
  ['a zero and then more of the name', b => { b[15] = 0; b[16] = 0x41; }],
  ['the CRC', b => { b[30] ^= 1; }],
  ['a glyph byte (the CRC covers the glyphs)', b => { b[32 + 1] ^= 0x80; }],
  ['the slot one byte short', b => b.subarray(0, SLOT_BYTES - 1)],
];
for (const [what, spoil] of cases) {
  const b = bad1();
  const r = parseFont(spoil(b) || b);
  check(!r.ok, `parseFont: ${what} -> no font (${r.why})`);
}
{
  const b = new Uint8Array(SLOT_BYTES).fill(0xff);
  check(!parseFont(b).ok, 'parseFont: a blank slot is no font');
  check(parseFontHeader(b) === null, 'parseFontHeader: a blank slot is null');
  check(parseFontHeader(packFont(TINY))?.name === 'T', 'parseFontHeader: the name, from the first 32 bytes');
  check(parseFontHeader(packFont(TINY).subarray(0, 32))?.height === 2, 'parseFontHeader: 32 bytes are enough');
}

// ---- what packFont refuses
for (const [what, font] of [
  ['width 0', { ...TINY, width: 0 }],
  ['width 16', { ...TINY, width: 16 }],
  ['height 15', { ...TINY, height: 15 }],
  ['63 glyphs', { ...TINY, glyphs: TINY.glyphs.slice(0, 63) }],
  ['a glyph of the wrong size', { ...TINY, glyphs: [new Uint8Array(2), ...TINY.glyphs.slice(1)] }],
  ['a name of 16 characters', { ...TINY, name: 'ABCDEFGHIJKLMNOP' }],
  ['a name that is not ASCII', { ...TINY, name: 'CAFÉ' }],
]) {
  let threw = false;
  try { packFont(font); } catch { threw = true; }
  check(threw, `packFont: ${what} is refused`);
}

// ---- the pixels to glyphs
{
  const bar = (w, h, v) => Uint8Array.from({ length: w * h }, (_, i) => {
    const x = v(i % w, (i / w) | 0);
    return typeof x === 'number' ? x : x ? 255 : 0;
  });
  const planes = Array.from({ length: GLYPH_COUNT }, () => bar(8, 3, () => false));
  planes[0x41 - 0x20] = bar(8, 3, col => col === 2 || col === 3);          // a full-height bar in columns 2 and 3
  const g = glyphsFromAlpha(planes, { width: 8, height: 3, threshold: 128 });
  check(g.length === GLYPH_COUNT && g[0].length === 8, 'glyphsFromAlpha: 64 glyphs of a byte a column');
  check(hex(g[0x41 - 0x20]) === '0000' + '0707' + '00000000', `glyphsFromAlpha: a 3-row bar is the bits 0 to 2 (${hex(g[0x41 - 0x20])})`);
  check(g[0x42 - 0x20].every(v => v === 0), 'glyphsFromAlpha: an empty plane is an empty glyph');

  const faint = Array.from({ length: GLYPH_COUNT }, () => bar(8, 2, () => false));
  faint[1] = bar(8, 2, () => true);
  check(hex(glyphsFromAlpha(faint, { width: 8, height: 2, threshold: 200 })[1]) === '0303030303030303',
    'glyphsFromAlpha: everything at 255 with a threshold of 200');
  const mid = Array.from({ length: GLYPH_COUNT }, () => bar(8, 2, () => false));
  mid[1] = bar(8, 2, () => 150);
  check(glyphsFromAlpha(mid, { width: 8, height: 2, threshold: 200 })[1].every(v => v === 0),
    'glyphsFromAlpha: 150 is below a threshold of 200');
  check(hex(glyphsFromAlpha(mid, { width: 8, height: 2, threshold: 100 })[1]) === '0303030303030303',
    'glyphsFromAlpha: and above a threshold of 100');

  const line = Array.from({ length: GLYPH_COUNT }, () => bar(8, 2, () => false));
  line[2] = bar(8, 2, col => col === 1);
  check(hex(glyphsFromAlpha(line, { width: 8, height: 2, threshold: 128 })[2]) === '0003000000000000', 'no smear: one column');
  check(hex(glyphsFromAlpha(line, { width: 8, height: 2, threshold: 128, smear: true })[2]) === '0003030000000000',
    'smear: the column and the one to its right');

  let threw = false;
  try { glyphsFromAlpha(planes, { width: 8, height: 3, threshold: 128, smear: 'x' }); } catch { threw = true; }
  check(!threw, 'glyphsFromAlpha: a smear flag that is not true or false is taken as false');
  threw = false;
  try { glyphsFromAlpha(planes.slice(0, 63), { width: 8, height: 3 }); } catch { threw = true; }
  check(threw, 'glyphsFromAlpha: 63 planes are refused');
}

console.log(bad ? `FAIL: ${bad}` : 'fontpack: all passed');

// ---- the file the C test reads: the tiny font, and what the JS says 'A' looks like
const dir = process.argv.includes('--write') ? process.argv[process.argv.indexOf('--write') + 1] : null;
if (dir) {
  mkdirSync(dir, { recursive: true });
  const bytes = packFont(TINY);
  writeFileSync(join(dir, 'tiny-font.bin'), bytes);
  const f = parseFont(bytes), g = f.glyphs[0x41 - 0x20];
  const rows = Array.from({ length: f.height }, (_, row) =>
    Array.from({ length: f.width }, (_, col) => ((g[col * f.bpc + (row >> 3)] >> (row & 7)) & 1) ? '#' : '.').join(''));
  writeFileSync(join(dir, 'tiny-font.json'), JSON.stringify({ width: f.width, height: f.height, name: f.name, rows }, null, 1));
  console.log(`fontpack: wrote ${join(dir, 'tiny-font.bin')} and its 'A' (${rows.join('/')})`);
}
process.exit(bad ? 1 : 0);
