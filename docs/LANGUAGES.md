# Screen languages

The firmware's screens can be built in English, Spanish, German, Polish, Czech, Russian, Italian, French, Turkish or
Simplified Chinese. One image holds one language.

| Value | Language |
| --- | --- |
| `UI_LANGUAGE=0` | English (the default) |
| `UI_LANGUAGE=1` | Spanish |
| `UI_LANGUAGE=2` | German |
| `UI_LANGUAGE=3` | Polish |
| `UI_LANGUAGE=4` | Czech |
| `UI_LANGUAGE=5` | Russian |
| `UI_LANGUAGE=6` | Italian |
| `UI_LANGUAGE=7` | French |
| `UI_LANGUAGE=8` | Turkish |
| `UI_LANGUAGE=9` | Simplified Chinese (简体中文), 12 x 12 Han face as a font pack on the external flash, installed from the Apps page; English without it ([CHINESE.md](CHINESE.md)) |

Choose it on the web page ("Screen language", also in Radio options) or with `make UI_LANGUAGE=1`.

The Spanish, German, Polish, Czech, Russian, Italian, French and Turkish words are machine written. A Czech speaker has read the Czech ones; a speaker of
each of the others should check them. The Simplified Chinese words were written for this port and are not yet checked by
a wider group of speakers ([CHINESE.md](CHINESE.md)).

## What is translated

The menu, the main screen's messages, the help pages and the firmware's own screens (system info, task manager, FM
radio, update and so on).

Not translated: the core image (update mode), apps from the apps repository, preset text messages and Morse sent over
the air, key names (MENU, EXIT, PTT), and the monitor's own reply lines (`@ok`, `@err`, `screen ...`).

## Fixing a word

Edit its line in `src/lang/es.h`, `de.h`, `pl.h`, `cs.h`, `it.h`, `fr.h`, `tr.h`, `zh.h` or `ru.txt` (then `python tools/mklang.py`), and run `python tests/lang_host.py`.

## Adding a word to a screen

1. Add it to `src/lang/en.h`, with the most columns a translation may take.
2. Use its name (`TR_...`) in the code, and include `lang/lang.h`.
3. Add it to the other language files. A word a file does not have shows in English.

## Adding a language

Add `src/lang/xx.h`, a branch for it in `src/lang/lang.h`, and its name in `web/lib/i18n.js`, `web/lib/features.js` and
`web/tools/mksite.py`, and its code in `web/tools/i18n.py`. `UI_LANGUAGE` takes the number of bits in `UI_LANGUAGE_BITS` in `features.mk` (4 now) in the
build-settings code (`web/lib/cfg.js`, `Makefile`): values 0 to 15 fit, so 10 to 15 are free (an older version used 3
bits). One image holds one language. A language with letters the built-in 5 x 7 face has not got needs its own glyphs,
as Simplified Chinese does ([CHINESE.md](CHINESE.md)).

## Limits

- One line is 21 columns. A translated line may also be at most 21 bytes, and an accented letter is two. In the Chinese
  build a Han character is two columns and three bytes (at most 7 to a line), the 12 px face is used instead of
  the 5 x 7 one, and the Han glyphs come from the font pack on the external flash; without it the build shows
  English ([CHINESE.md](CHINESE.md)).
- The fonts have the accented letters of Western Europe, of Polish, Czech and Turkish, and the Russian capitals, in every build. They have no inverted question or exclamation marks.
- Where code writes digits into a word, it must take the place from the word's length (`sizeof`), not a fixed number.
- The Russian words are stored one byte a letter, so a line holds 21 of them. `ru.h` is made from `ru.txt`.
- In the Russian build the second side is shown as the Cyrillic Be (`Б`) in the side badge, the A/B value and `SHOW B AS`, and the menu title is `МЕНЮ`; side A looks the same as in English.
- Screen text sent to the PC or phone over the link is UTF-8 in every language. The Russian build converts its one-byte Cyrillic before it sends.
- Turkish words are written in capitals in `tr.h`: the fonts draw a small `i` as `I`, never as `İ`.

## Screens

In the emulator: the button help, the menu, a menu section and the About page.

| Spanish | German | Polish | Czech | Russian | Italian | French | Turkish |
| --- | --- | --- | --- | --- | --- | --- | --- |
| ![Spanish](screenshots/lang-es.png) | ![German](screenshots/lang-de.png) | ![Polish](screenshots/lang-pl.png) | ![Czech](screenshots/lang-cs.png) | ![Russian](screenshots/lang-ru.png) | ![Italian](screenshots/lang-it.png) | ![French](screenshots/lang-fr.png) | ![Turkish](screenshots/lang-tr.png) |

The Simplified Chinese screens use the 12 x 12 face described in [CHINESE.md](CHINESE.md).
