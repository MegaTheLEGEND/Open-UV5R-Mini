# Simplified Chinese (简体中文, `UI_LANGUAGE=9`)

The firmware's own screens, help pages and messages in Simplified Chinese, and the web page in Chinese. Built with
`make UI_LANGUAGE=9`, or on the web page's **Screen language** list (also under Radio options). One image holds one
language. The other languages are unchanged: every Chinese-only file and layout is behind `#if UI_LANGUAGE == 9`, and
other values build the same screens, fonts and layouts as before.

The 12 x 12 **Han glyphs are not in the system image**: the image has 45 KB free at most and the glyph table took
45 KB of it. They are a **font pack on the radio's external flash**, a hidden app of the shelf (id 63, `ZH FONT`,
48,306 bytes), installed and removed on the web page's Apps tab like any other app of the external flash
(`web/fonts/zh.bin`, `src/ui/extfont.c`). **Without the pack the Chinese build shows English**: every word exists in
both languages in the image, and the build picks one at start-up.

Issues: [#323](https://github.com/MegaTheLEGEND/Open-UV5R-Mini/issues/323) (Simplified Chinese),
[#251](https://github.com/MegaTheLEGEND/Open-UV5R-Mini/issues/251) (the BA4KKG fork's external-flash font).

## What the Chinese build adds

- **Words in both languages**: `src/lang/zh.h`, 511 words (every `TR_` name `en.h` has, max column counts included).
  `tools/mklang.py` generates `src/lang/zh_rt.h` from `zh.h` and `en.h`: for every name the two literals `TR_X_Z`
  (Chinese) and `TR_X_E` (English), the enum `TR_ID_X`, `TR_WORDS(X)`, and `#define TR_X LANG_Word(TR_ID_X)`.
  The table of both wordings is `src/lang/zhwords.c` in the system image: `LANG_Word(id)` returns the Chinese word
  while the pack is there (`EXTFONT_Ok()`), the English one otherwise. App modules and built-in apps call
  `LANG_Word` through the module API and carry neither wording, which is what keeps them inside their flash units
  (the FM radio module is 7,732 of its 8,192 bytes). For what has to be constant at compile time (static tables,
  `sizeof`, text joined at run time) `src/lang/lang.h` adds `TR_Z(name)`, `TR_E(name)`, `TR_SIZE(name)` and, for the
  wording tables in `app.c`, `WORD_TABLE(name)` / `PICK_WORDS(name)`; the zh build picks the table at run time, the
  others take the single one. The three words added by this port (`TR_HARDWARE`, `TR_APP_FCOPY`, `TR_APP_MISSING`)
  are also in all other language files, so every language shows them too.
- **A 12 x 12 face as a font pack**: `tools/gen_cjkfont.py` packs 2515 Han glyphs from
  [Fusion Pixel 12px](https://github.com/TakWolf/fusion-pixel-font) (SIL OFL 1.1; `third_party/fusion-pixel/`), the
  code points of `tools/zh_glyphs.json`, into `web/fonts/zh.bin`. The image is a module as the shelf takes it
  (`ModHead_t`, `AppDef_t`, name) with a glyph table behind: hidden (`MOD_F_HIDDEN`, so no menu, task manager or app
  list shows it), id 63, `ZH FONT`, version 1.0, at most 49,152 bytes (`MAP_BIG_LEN`); 48,306 bytes now: 12 sectors
  of the external flash for the image, plus the 2 data sectors the shelf keeps for every app. The pack:

      0x68  PackHead_t: magic "ZHF1", version 1, count, block 32, index_off, table_off, glyphs_off
      index 4 bytes a block: u16 first code point, u16 offset of the block from table_off (79 blocks)
      table a block: u16 first code point, then count-1 steps (one byte; 0xFF then u16 over 254)
      glyphs count x 18 bytes: bit i of byte i >> 3 is pixel (row = i / 12, column = i % 12)

  `src/ui/extfont.c` reads it: `EXTFONT_Init()` after `SHELF_Init(); MODULES_Reshelve();` finds the shelf app by id
  and name, reads its head through `SHELF_ReadHead` and checks the pack header; `EXTFONT_Ok()`, `EXTFONT_Lookup()` (a
  binary search over the index, two bytes a step, and the matching block read into a 95-byte stack buffer),
  `EXTFONT_Glyph()` and `EXTFONT_State()`. `src/ui/cjkfont.c` is the 6 x 12 ASCII face of the same font (95 glyphs,
  in the image); `src/ui/helper.c` draws ASCII from it and Han from the pack, so nothing is read from the external
  flash for English text. The system image keeps the 12 px code and the ASCII face (about 15.6 KB); the 45 KB glyph
  table left it. `src/ui/cjk_table.c/.h` is gone. `sources.mk` adds `lang/zhwords.c`, `ui/cjkfont.c` and
  `ui/extfont.c` only when `UI_LANGUAGE=9`.
- **English without the pack**: at start-up `app.c` calls `EXTFONT_Init()` after the shelf is up and shows
  `FONT MISSING` (ASCII) as a note when no usable pack is there or it cannot be read. Every `TR_` word, the help
  pages of the built-in apps (`builtin_help()` in `app.c`), the task manager's titles and app names and the RDS
  programme types (`src/radio/rds.c`) test `EXTFONT_Ok()`: without the pack the screens read in English. Han channel
  names in that state draw `?` through the 9 x 12 font. The pack can be installed or deleted at any time; the radio
  restarts after the transfer and picks the language it finds.
- **12 px text**: `UI_PrintString12`, `UI_PrintString12S`, `UI_PrintPadded12`, `UI_InkExtent` and the UTF-8 aware
  `FONT_Columns` / `FONT_Length` / `FONT_HasCJK` in `src/ui/helper.c`, `helper.h`, `font.h`.
- **Screens laid out for 12 px** (only in the zh build): the status bar (`status.c`), the main screen panels
  (`screen_main.c`), the menu (`screen_menu.c`), the help pages (`screen_help.c`), the built-in apps' screens
  (`screen_apps.c`: signal meter, info, RDS, FM radio, HEARD list), the ABOUT page and its six rows (`app.c`),
  SYSTEM INFO (`sysinfo.c`), the task manager (`taskman.c`), the updater (`updater.c`) and FM radio
  (`fmradio.c`). Everywhere else the same functions keep the original 5 x 7 text and layout.
- **Chinese channel and app names**: `CHANNEL_Decode` keeps bytes above `0x7F` and `CHANNEL_Rename` checks UTF-8
  (`src/store/channels.c`), so a 12-byte name holds four Han characters. `CHANNEL_Rename` checks
  `len + n > CHANNEL_NAME_MAX` before it takes a multi-byte character: without that check a 16-byte name (with
  `ENABLE_CHANNEL_NAMES16=1`) walked past the 16-byte cap and wrote over the stack (`tail[4]` in the suffix path);
  `tests/channel_names_host.py` now builds `channels.c` with `UI_LANGUAGE=9` under AddressSanitizer for it. With
  `ENABLE_CHANNEL_NAMES16=1` the suffix check (`name_tail`) accepts the UTF-8 bytes too in the zh build, so a
  16-byte name holds five Han or four Han and four ASCII. `screen_main.c` draws a name with such bytes through the
  12 px face (the 9 x 12 face has no Han and would show `?`). The radio's own keypad entry is ASCII; names with Han
  come from a channel record / clone image.
- **RDS programme types**: the 32 RBDS names in Chinese in `src/radio/rds.c` (four Han each, so `PTY n ` and the name
  still fit one line), with the English table kept for every other language and when the pack is missing.
- **App names and help**: the built-in FM app is `FM广播`; the menu shows SPECTRUM and FCOPY through `TR_SPECTRUM` and
  `TR_APP_FCOPY` (`app_label` in `app.c`), because the external-flash shelf keeps names to 12 printable ASCII bytes.
  The hand-written help of the apps that live outside the system image (FM radio, weather, HEARD, task manager,
  system info, update) is Chinese in `builtin_help()` in `app.c`, which the help screen asks when the pack is there
  and the module's own `help` field (the English literal, `TR_E`) otherwise.
- **One module API addition**: `LANG_Word` is appended at the end of the `fn` list in `src/module/modules.def`
  (`python tools/mkapi.py`: `api.S`, `api.ld`, `modules.h`, `sysapi.ld`, `appver.txt`; `API_COUNT` 219 to 220) and
  `python tools/mkapi.py --release` writes it into `tools/api.baseline`. No existing entry moved or changed;
  `tests/api_baseline_host.py` and `tests/stamp_host.py` pass. The task manager's source changed under the same
  version (`--same`): the new strings are only used in the zh build, no other build needs an update.
- **Web page**: `web/lang/zh.json` (1334 of 1334 phrases), `zh` added to `web/lib/i18n.js` (`LANGS`, code 9),
  `web/lib/features.js`, `web/tools/i18n.py` and `web/tools/mksite.py`, and `UI_LANGUAGE`'s comment in `features.mk`.
- **Tests and tools**: `tests/lang_host.py` takes the Han list from `web/fonts/zh.bin` (through
  `tools/gen_cjkfont.py`'s `parse()`), checks that `zh_rt.h` is what `zh.h` and `en.h` make (`tools/mklang.py`),
  measures a Han character as two columns and still enforces the 21-column / 21-byte limits.
  `tests/zhpack_host.mjs` checks the pack's header and what `loadZhPack` gives `install()`.
  `python tools/gen_cjkfont.py --check` checks `web/fonts/zh.bin` against `tools/zh_glyphs.json`. `make check` runs
  all three.

## Installing the pack

Radio: a build made with Simplified Chinese (`UI_LANGUAGE=9`); the pack goes on the shelf, so any current build has
room for it (14 of 255 sectors: 12 of image and 2 data; 48 KB of image).

1. On the web page's **Apps** tab, connect the radio. Under **Other** is **Chinese language pack**. **Install**, then
   **Apply**: the radio asks `ZH FONT`, press MENU, the pack goes in, the radio restarts. Without the pack the zh
   build runs in English, so this works before anything Chinese is on the screen.
2. **Delete** on the same card takes it out again (`xrm 3F`), for room or another pack; the radio restarts back into
   English.
3. **Install others** and the other bulk buttons leave the pack alone; it is not in the site's app market
   (`web/lib/market.js` hides the shelf entry) and has a row of its own in `web/apps.js` (`zhRow()`).
   `web/lib/zhpack.js` fetches `fonts/zh.bin`, checks the module and pack headers and the glyph count, and hands
   `install()` the app (`ext: true`, id 63, size, CRC). `web/tools/mksite.py` copies `web/fonts/zh.bin` to the site
   like any other page file; `web/sw.js` does not keep it in the offline shell.

Over the cable without the page: `tools/radio_update.py` has no `xmod` option yet; use the page or the monitor's
`up xmod LEN CRC` (`docs/PATCH-UPDATE.md`).

## Limits

- A line is at most 21 columns and 21 bytes, as in the other languages. A Han character is two columns and three
  bytes, so a line holds at most 7 Han characters. `tests/lang_host.py` checks every word of `zh.h` against its
  English `max` and the 21-byte buffer.
- The 2515 glyphs are GB2312 characters: the 361 different Han characters `zh.h` uses, the RDS names, and common
  characters kept for channel names and later wording. A character outside the pack draws as `?`. To add one, add
  its code point to `tools/zh_glyphs.json` and regenerate; a pack may grow to 49,152 bytes (the shelf's one-piece
  limit), room for about 150 more glyphs at 18 bytes each.
- Without the pack the build is English. There is no partial Chinese: either the pack is there and readable, or
  every word falls back.
- Other apps (the ones from the apps repository), preset text messages and Morse sent over the air stay as they are;
  the core update-mode loader is unchanged.
- Zone names stay plain ASCII (the zone format and the web page both require it).
- The web page's channel editor still requires ASCII names, as for every language; UTF-8 names are kept and drawn when
  they arrive in the radio's channels (for example from a clone file or the programming link).
- The Chinese strings were written for this port and are not yet checked by a larger group of Chinese-speaking hams.

## Build sizes (main at 461e69d, default switches)

| Image | File | System | Free in system |
| --- | --- | --- | --- |
| English, NRF | 429,448 B | 248,256 B | 63,040 B |
| English, NRFB | 429,448 B | 248,672 B | 62,624 B |
| Chinese, NRF | 429,364 B | 266,216 B | 45,080 B |
| Chinese, NRFB | 429,364 B | 266,648 B | 44,648 B |

The system area is 311,296 bytes (`SYSTEM_END - SYSTEM_START`). The system image of the Chinese build is 17,960
bytes larger than the English NRF one: the 511 words in both languages (`zhwords.c`), the 12 px ASCII face
(`cjkfont.c`), the pack reader and the 12 px layouts. The 48,306-byte glyph pack lives on the external flash, not
in the image; with it installed 14 of the 255 sectors of the shelf are taken (12 of image and 2 of its own data,
about 56 KB of 1,020 KB).

## Tests run

- `python tests/lang_host.py`: `all passed` (all 9 languages; zh columns 2 for Han, glyphs present in
  `web/fonts/zh.bin`, `zh_rt.h` in step with `zh.h` and `en.h`, bytes and joined lines within limits).
- `node tests/zhpack_host.mjs`: `all passed` (the pack's size and header, the app `loadZhPack` hands `install()`,
  damaged packs refused). `python tools/gen_cjkfont.py --check`: `zh.bin: 2515 glyphs, 48306 bytes`.
- `python tools/mkapi.py --check`: clean (`LANG_Word` in `api.baseline`); `python tests/api_baseline_host.py` and
  `python tests/stamp_host.py`: `all ok`.
- `python tests/web_i18n_host.py`: `ALL OK`, zh 1334 of 1334; the other languages miss the two new phrases and show
  them in English.
- `python tests/channel_names_features_host.py` and `python tests/channel_names_host.py`: pass, including the new
  `UI_LANGUAGE=9` build of `channels.c` with AddressSanitizer (the 16-byte cap, five Han in 16 bytes, a character
  cut short refused). Without the `len + n` check the same test reports `tail[4]` out of bounds.
- `python tests/heard_host.py`, `fmradio_host.py`, `help_host.py`, `version_host.py`, `program_fail_host.py`,
  `rxinput_host.py`, `rds_host.py`, `ui_preview.py`: pass. `node tests/fontpack_host.mjs`,
  `node tests/installs_host.mjs`, `node tests/webpage_open_host.mjs`: pass.
- Built (offline wasm toolchain, see `tests/web_build.mjs` / the site's builder): English NRF and NRFB, Chinese NRF
  and NRFB. The modules that live outside the system image fit their units: weather 1,604 B (2 KB), heard 720 B
  (2 KB), FM radio 7,732 B (8 KB), system info 1,020 B (2 KB), task manager 1,920 B (4 KB).
- Hardware: the earlier in-image version (v1.0.29b of this port, same 2515 glyphs) was flashed on a radio (NRFB
  V0.05, hardware V1.7) and ran: Chinese menu, help, ABOUT, status bar, 12 px channel names and the built-in apps.
  **This rebased branch with the external pack has been built and host-tested, not yet flashed or installed on a
  radio.** When trying it: flash the zh build, open the Apps tab, install **Chinese language pack**, and check the
  English screens before the install and the `FONT MISSING` note.

## Regenerating the glyph pack

`web/fonts/zh.bin` is generated from a U5CF font pack of the whole Fusion Pixel 12px face and the code point list
`tools/zh_glyphs.json` (2515 code points):

    python tools/gen_cjkfont.py FONT_BIN          # writes web/fonts/zh.bin
    python tools/gen_cjkfont.py --check           # verifies the checked-in pack
    python tools/gen_cjkfont.py FONT_BIN --check  # and that it is what FONT_BIN makes

`FONT_BIN` is any U5CF pack of the face; the BA4KKG fork's `tools/stock/font.bin` (see #251) is one. The font image
is not kept in this repository; the code point list `tools/zh_glyphs.json` and the generated `web/fonts/zh.bin` are
(the pack is committed, `.gitignore` makes an exception for it, because the web page serves it). Licence and source:
[third_party/fusion-pixel](../third_party/fusion-pixel/README.md). If the regenerated pack changes size, update
`ZH_PACK.size` in `web/lib/zhpack.js`; `tests/zhpack_host.mjs` fails until they agree.

## The screens in the zh build

- Main screen: 14 px status bar, side badges and 12 px text; channel names with Han characters are drawn by the same
  face.
- Menu: 14 px rows (6 a screen), value column shared with the help pages' action column.
- Help: 7 rows of 14 px (key, action, note), notes wrap by columns.
- ABOUT: six 14 px rows (name, version, build, radio base, hardware, rescue) and the key hint on the bottom rule.
- The menu's ABOUT entry shows `ZH-HANS COMMUNITY` under the version in yellow.

More on the other languages: [LANGUAGES.md](LANGUAGES.md).
