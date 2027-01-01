// The Simplified Chinese font pack (docs/CHINESE.md): the 12 x 12 Han glyphs in the external flash as a hidden app of
// the shelf (src/ui/extfont.h: id 63, name "ZH FONT", at most 49152 bytes). It is not part of the system image, so
// the Apps page installs it from fonts/zh.bin as any app of the external flash (lib/updater.js: xmod ... end).
// No DOM, so node imports it (tests/zhpack_host.mjs).
import { crc32 } from './patch.js';

export const ZH_PACK = { id: 63, name: 'ZH FONT', ver: 0x100, file: 'fonts/zh.bin', size: 48306, sectors: 14, maxBytes: 49152, packAt: 0x68 };

const u16 = (d, o) => d[o] | (d[o + 1] << 8);
const u32 = (d, o) => (d[o] | (d[o + 1] << 8) | (d[o + 2] << 16) | (d[o + 3] << 24)) >>> 0;
const ascii = (d, o, s) => s.split('').every((c, i) => d[o + i] === c.charCodeAt(0));

// Throws what is not a pack this system takes; returns its glyph count. The header is what tools/gen_cjkfont.py
// writes and src/ui/extfont.c reads: ModHead_t (0), AppDef_t (0x40), the name (0x60), then PackHead_t at 0x68
// (magic "ZHF1", version, count, block, index_off, table_off, glyphs_off) and the index, table, glyphs behind it.
export function checkZhPack(data) {
  if (!(data instanceof Uint8Array)) throw new Error('the font pack is not bytes');
  if (data.length < ZH_PACK.packAt + 16 || data.length > ZH_PACK.maxBytes)
    throw new Error(`the font pack is ${data.length} bytes: at most ${ZH_PACK.maxBytes}`);
  if (data[0] !== 0x4d || data[1] !== 0x4f || data[2] !== 0x44 || data[3] !== 0x31 || u32(data, 12) !== data.length)
    throw new Error('not a font pack');
  if (data[32] !== ZH_PACK.id || data[33] !== 0x0e || data[34] !== 0 || data[35] !== 0 || u32(data, 36) !== 4 || u16(data, 40) !== ZH_PACK.ver
      || u16(data, 4) !== 1 || u16(data, 6) !== 0 || u32(data, 8) !== 0x01e6b040 || !ascii(data, 0x60, ZH_PACK.name + '\0'))
    throw new Error('not the Chinese font pack');
  const o = ZH_PACK.packAt, magic = u32(data, o), ver = u16(data, o + 4), n = u16(data, o + 6), block = u16(data, o + 8);
  const index = u16(data, o + 10), table = u16(data, o + 12), glyphs = u16(data, o + 14);
  const blocks = Math.ceil(n / block);
  if (magic !== 0x3146485a || ver !== 1 || block !== 32 || !n || index !== o + 16 || table !== index + 4 * blocks
      || glyphs > data.length || glyphs + n * 18 !== data.length)
    throw new Error('the font pack is damaged');
  return n;
}

// The app as install() takes it, from the site's fonts/zh.bin
export async function loadZhPack(base, get = (u, o) => fetch(u, o)) {
  const r = await get(base + ZH_PACK.file, { cache: 'no-cache' });
  if (!r.ok) throw new Error(`${ZH_PACK.file}: ${r.status}`);
  const data = new Uint8Array(await r.arrayBuffer());
  checkZhPack(data);
  /* sectors as the shelf counts them (module/shelf.c: image pages, then the two data sectors) */
  const sectors = Math.ceil((data.length + 256) / 4096) + 2;
  return { name: ZH_PACK.name, ext: true, id: ZH_PACK.id, ver: ZH_PACK.ver, size: data.length, crc: crc32(data),
    api: 0x00010000, sectors, data };
}
