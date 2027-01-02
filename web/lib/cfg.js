// The build-settings code: which switch values an image was made with, short enough to sit in its build name
// (docs/PATCH-UPDATE.md). One bit per switch of features.mk, in its order, two bits for REGION (0-3), UI_LANGUAGE_BITS for UI_LANGUAGE, as hex.
// The Makefile computes the same code for a build made with make (CFG_HEX; tests/web_make_host.py checks the two
// agree), so a page can rebuild a radio's exact system in any browser, not only the one that flashed it.

// switches that take more than 0 and 1: REGION (0 chosen in the menu, 1 US, 2 EU/UK, 3 AU), UI_LANGUAGE (0 English, 1 Spanish, 2 German, 3 Polish, 4 Czech, 5 Russian, 6 Italian, 7 French, 8 Turkish, 9 Simplified Chinese)
// A version says itself how many bits a switch takes (features.mk NAME_BITS); a version from before that had 3 for
// UI_LANGUAGE.
const width = f => f.bits || (f.name === 'UI_LANGUAGE' ? 3 : f.values ? 2 : 1);

export function cfgBits(features) { return features.reduce((n, f) => n + width(f), 0); }

// features: a version's switches; switches: {name: value}, a missing one at the version's default -> hex, no leading 0
export function cfgCode(features, switches = {}) {
  if (!features.length) return '';
  let bits = '';
  for (const f of features) {
    const v = +(switches[f.name] ?? f.default);
    bits += width(f) > 1 ? (v & ((1 << width(f)) - 1)).toString(2).padStart(width(f), '0') : v ? '1' : '0';
  }
  return BigInt('0b' + bits).toString(16);
}

// hex -> {name: value} with all of the version's switches; null when the code is not one this version's switches make
export function cfgSwitches(features, code) {
  const bits = cfgBits(features);
  if (!features.length || !/^[0-9a-f]{1,16}$/.test(code || '')) return null;
  if (BigInt('0x' + code) >= (1n << BigInt(bits))) return null;
  const all = BigInt('0x' + code).toString(2).padStart(bits, '0'), out = {};
  let at = 0;
  for (const f of features) {
    out[f.name] = parseInt(all.slice(at, at + width(f)), 2);
    at += width(f);
  }
  return out;
}
