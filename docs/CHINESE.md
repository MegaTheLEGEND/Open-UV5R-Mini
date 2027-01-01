# Simplified Chinese (简体中文, `UI_LANGUAGE=9`)

The firmware's own screens, help pages and messages in Simplified Chinese, and the web page in Chinese. Built with
`make UI_LANGUAGE=9`, or on the web page's **Screen language** list (also under Radio options). One image holds one
language. The other languages are unchanged: every Chinese-only file and layout is behind `#if UI_LANGUAGE == 9`, and
other values build the same screens, fonts and layouts as before.

Issues: [#323](https://github.com/MegaTheLEGEND/Open-UV5R-Mini/issues/323) (Simplified Chinese),
[#251](https://github.com/MegaTheLEGEND/Open-UV5R-Mini/issues/251) (the BA4KKG fork's external-flash font).

## What the Chinese build adds

- **Words**: `src/lang/zh.h`, 511 words (every `TR_` name `en.h` has, max column counts included), selected in
  `src/lang/lang.h`. The three words added by this port (`TR_HARDWARE`, `TR_APP_FCOPY`, `TR_APP_MISSING`) are also in
  all other language files, so every language shows them too.
- **A 12 x 12 face, in the image**: `src/ui/cjk_table.c` holds 2515 Han glyphs (sorted `u16` code points and 18-byte
  glyphs, 12 x 12 bits row by row) and `src/ui/cjkfont.c` the 95 half-width 6 x 12 ASCII glyphs. They come from
  [Fusion Pixel 12px](https://github.com/TakWolf/fusion-pixel-font) (SIL OFL 1.1; `third_party/fusion-pixel/`).
  **Nothing is read from or written to the external flash**: the apps area at `0x100000` and its fence stay as they
  are, there is no font pack to install, and no flash layout changes.
- **12 px text**: `UI_PrintString12`, `UI_PrintString12S`, `UI_PrintPadded12`, `UI_InkExtent` and the UTF-8 aware
  `FONT_Columns` / `FONT_Length` / `FONT_HasCJK` in `src/ui/helper.c`, `helper.h`, `font.h`. `sources.mk` adds
  `cjkfont.c`, `extfont.c` and `cjk_table.c` only when `UI_LANGUAGE=9`, so other images do not carry the table.
- **Screens laid out for 12 px** (only in the zh build): the status bar (`status.c`), the main screen panels
  (`screen_main.c`), the menu (`screen_menu.c`), the help pages (`screen_help.c`), the built-in apps' screens
  (`screen_apps.c`: signal meter, info, RDS, FM radio, HEARD list), the ABOUT page and its six rows (`app.c`),
  SYSTEM INFO (`sysinfo.c`), the task manager (`taskman.c`), the updater (`updater.c`) and FM radio
  (`fmradio.c`). Everywhere else the same functions keep the original 5 x 7 text and layout.
- **Chinese channel and app names**: `CHANNEL_Decode` keeps bytes above `0x7F` and `CHANNEL_Rename` checks UTF-8
  (`src/store/channels.c`), so a 12-byte name holds four Han characters. `screen_main.c` draws a name with such bytes
  through the 12 px face (the 9 x 12 face has no Han and would show `?`). The radio's own keypad entry is ASCII; names
  with Han come from a channel record / clone image.
- **RDS programme types**: the 32 RBDS names in Chinese in `src/radio/rds.c` (four Han each, so `PTY n ` and the name
  still fit one line), with the English table kept for every other language.
- **App names**: the built-in FM app is `FM广播`; the menu shows SPECTRUM and FCOPY through `TR_SPECTRUM` and
  `TR_APP_FCOPY` (`app_label` in `app.c`), because the external-flash shelf keeps names to 12 printable ASCII bytes.
- **One module API addition**: `UI_HeardDraw` is appended at the end of the `fn` list in `src/module/modules.def`
  (`tools/mkapi.py`: `api.S`, `api.ld`, `modules.h`, `sysapi.ld`, `appver.txt`) and recorded in `tools/api.baseline`
  by the release step. No existing entry moved or changed; in builds without the zh HEARD list the weak stub answers
  0. `tests/api_baseline_host.py` passes.
- **Web page**: `web/lang/zh.json` (1332 of 1332 phrases), `zh` added to `web/lib/i18n.js` (`LANGS`, code 9),
  `web/lib/features.js`, `web/tools/i18n.py` and `web/tools/mksite.py`, and `UI_LANGUAGE`'s comment in `features.mk`.
- **Tests and tools**: `tests/lang_host.py` measures a Han character as two columns, draws Han characters that are in
  `cjk_table.c`, and still enforces the 21-column / 21-byte limits; `tools/gen_cjkfont.py` and `tools/zh_glyphs.json`
  regenerate `cjk_table.c/.h` (see below).

## Limits

- A line is at most 21 columns and 21 bytes, as in the other languages. A Han character is two columns and three
  bytes, so a line holds at most 7 Han characters. `tests/lang_host.py` checks every word of `zh.h` against its
  English `max` and the 21-byte buffer.
- The 2515 glyphs are GB2312 characters: the 361 different Han characters `zh.h` uses, the RDS names, and common
  characters kept for channel names and later wording. A character outside the table draws as `?`. To add one, add
  its code point to `tools/zh_glyphs.json` and run the generator; the firmware has room for a few thousand more (see
  sizes).
- Other apps (the ones from the apps repository), preset text messages and Morse sent over the air stay as they are;
  the core update-mode loader is unchanged.
- Zone names stay plain ASCII (the zone format and the web page both require it).
- The web page's channel editor still requires ASCII names, as for every language; UTF-8 names are kept and drawn when
  they arrive in the radio's channels (for example from a clone file or the programming link).
- The Chinese strings were written for this port and are not yet checked by a larger group of Chinese-speaking hams.

## Build sizes (main at 461e69d, default switches)

| Image | File | System | Free in system |
| --- | --- | --- | --- |
| English, NRF | 429,448 B | 248,316 B | 62,980 B |
| English, NRFB | 429,448 B | 248,732 B | 62,564 B |
| Chinese, NRF | 429,540 B | 299,936 B | 11,360 B |
| Chinese, NRFB | 429,540 B | 300,368 B | 10,928 B |

The system area is 311,296 bytes (`SYSTEM_END - SYSTEM_START`). The Chinese face (glyph table, ASCII face and 12 px
code) costs about 51.6 KB in the NRF image, which leaves about 11 KB free. The zh build also compiles with
`ENABLE_CHANNEL_NAMES16=1` (system 305,424 B, 5,872 B free) and with FM, FM transmit and HEARD turned off
(213,400 B system).

## Tests run

- `python tests/lang_host.py`: `all passed` (all 9 languages; zh columns 2 for Han, glyphs present in `cjk_table.c`,
  bytes and joined lines within limits).
- `python tools/mkapi.py --check` and `python tests/api_baseline_host.py`: all ok.
- `python tests/web_i18n_host.py`: `ALL OK`, every language 1332 of 1332; `python web/tools/i18n.py`: 0 missing,
  0 broken, 0 unused for every language.
- `python tests/channel_names_features_host.py`: passes (JS, Python and make read `features.mk` alike).
- Built (offline wasm toolchain, see `tests/web_build.mjs` / the site's builder): English NRF and NRFB, Chinese NRF
  and NRFB, plus the two Chinese variants above. The English builds keep the upstream code paths; their images are
  about 190 bytes larger only because of the three new words and the `app_label` switch.
- Hardware: the v1.0.29b build of this port with the same 2515-glyph table was flashed on a radio (NRFB V0.05,
  hardware V1.7) and ran: Chinese menu, help, ABOUT, status bar, 12 px channel names and the built-in apps. This
  rebased branch (`main` 461e69d) has been built and host-tested but not yet flashed on a radio.

## Regenerating the glyph table

`src/ui/cjk_table.c` and `.h` are generated from a U5CF font pack of the whole Fusion Pixel 12px face and the code
point list `tools/zh_glyphs.json` (2515 code points):

    python tools/gen_cjkfont.py FONT_BIN          # writes src/ui/cjk_table.c and .h
    python tools/gen_cjkfont.py FONT_BIN --check  # verifies the checked-in files

`FONT_BIN` is any U5CF pack of the face; the BA4KKG fork's `tools/stock/font.bin` (see #251) is one. The pack
itself is not kept in this repository; the generated glyphs are. Licence and source:
[third_party/fusion-pixel](../third_party/fusion-pixel/README.md).

## The screens in the zh build

- Main screen: 14 px status bar, side badges and 12 px text; channel names with Han characters are drawn by the same
  face.
- Menu: 14 px rows (6 a screen), value column shared with the help pages' action column.
- Help: 7 rows of 14 px (key, action, note), notes wrap by columns.
- ABOUT: six 14 px rows (name, version, build, radio base, hardware, rescue) and the key hint on the bottom rule.
- The menu's ABOUT entry shows `ZH-HANS COMMUNITY` under the version in yellow.

More on the other languages: [LANGUAGES.md](LANGUAGES.md).
