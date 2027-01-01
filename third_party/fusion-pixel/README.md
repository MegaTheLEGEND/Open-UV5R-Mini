# Fusion Pixel 12px

The 12 x 12 Han glyphs and the 6 x 12 half-width ASCII face of the Simplified Chinese build
(`UI_LANGUAGE=9`, [docs/CHINESE.md](../../docs/CHINESE.md)) are bitmaps from **Fusion Pixel 12px**
(TakWolf, <https://github.com/TakWolf/fusion-pixel-font>), reused under its SIL Open Font License 1.1
(`LICENSE-OFL.txt`) with the copyright notice kept here.

No font file is kept in this repository: `src/ui/cjk_table.c` holds the 2515 glyphs the strings need
(18 bytes each, packed row by row) and `src/ui/cjkfont.c` the 95 ASCII glyphs (12 bytes each). The
glyph bitmap is a derivative of the font and stays under the OFL; the rest of the firmware keeps its
own licence ([LICENSE.md](../../LICENSE.md)).

How they were made: `tools/gen_cjkfont.py` reads a U5CF font pack of the whole face (the BA4KKG fork's
`tools/stock/font.bin`, see issue #251) and the code points in `tools/zh_glyphs.json`, and writes
`src/ui/cjk_table.c` and `.h`. `python tools/gen_cjkfont.py FONT_BIN --check` verifies the checked-in
table.
