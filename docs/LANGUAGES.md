# Screen languages

The firmware's screens can be built in English, Spanish, German or Polish. One image holds one language.

| Value | Language |
| --- | --- |
| `UI_LANGUAGE=0` | English (the default) |
| `UI_LANGUAGE=1` | Spanish |
| `UI_LANGUAGE=2` | German |
| `UI_LANGUAGE=3` | Polish |

Choose it on the web page ("Screen language", also in Radio options) or with `make UI_LANGUAGE=1`.

The Spanish, German and Polish words are machine written. A speaker of each language should check them.

## What is translated

The menu, the main screen's messages, the help pages and the firmware's own screens (system info, task manager, FM
radio, update and so on).

Not translated: the core image (update mode), apps from the apps repository, preset text messages and Morse sent over
the air, key names (MENU, EXIT, PTT), and the replies the radio sends over the cable or Bluetooth.

## Fixing a word

Edit its line in `src/lang/es.h`, `de.h` or `pl.h`, then run `python tests/lang_host.py`.

## Adding a word to a screen

1. Add it to `src/lang/en.h`, with the most columns a translation may take.
2. Use its name (`TR_...`) in the code, and include `lang/lang.h`.
3. Add it to the other language files. A word a file does not have shows in English.

## Adding a language

Add `src/lang/xx.h`, a branch for it in `src/lang/lang.h`, and its name in `web/lib/features.js` and
`web/tools/mksite.py`. `UI_LANGUAGE` holds 0 to 3, all taken: a fifth language
needs another bit in the build-settings code (`web/lib/cfg.js`, `Makefile`).

## Limits

- One line is 21 columns. A translated line may also be at most 21 bytes, and an accented letter is two.
- The fonts have the accented letters of Western Europe and of Polish. They have no inverted question or exclamation marks.
- Where code writes digits into a word, it must take the place from the word's length (`sizeof`), not a fixed number.

## Screens

In the emulator: the button help, the menu, a menu section and the About page.

| Spanish | German | Polish |
| --- | --- | --- |
| ![Spanish](screenshots/lang-es.png) | ![German](screenshots/lang-de.png) | ![Polish](screenshots/lang-pl.png) |
