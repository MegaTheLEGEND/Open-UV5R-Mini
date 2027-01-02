/* Open-UV5R-Mini: text and icon drawing. */
#ifndef UI_HELPER_H
#define UI_HELPER_H

#include <stdint.h>
#include "ui/icons.h"

/* Draw `str` at pixel (x, y), each font pixel `scale` x `scale` screen pixels; returns the next x. */
uint8_t UI_PrintString(const char *str, uint8_t x, uint8_t y, uint16_t fg, uint16_t bg, uint8_t scale);
#if UI_LANGUAGE == 9
/* The zh build's 12 px face: Han in 12x12 cells, ASCII and punctuation in 6x12 half-width cells. The other
 * builds keep the built-in 5x7 face and the code paths they had (docs/LANGUAGES.md). */
uint8_t UI_PrintString12(const char *str, uint8_t x, uint8_t y, uint16_t fg, uint16_t bg);
/* The same face at `scale`: 6x12 cells become 12x24 at scale 2 (the main screen's large line). */
uint8_t UI_PrintString12S(const char *str, uint8_t x, uint8_t y, uint16_t fg, uint16_t bg, uint8_t scale);
/* How wide the ink of `str` is and where it starts, in screen pixels at `scale`. A "1" inks only its last four
 * columns of the cell and a space has none, so a value centred on its cells sits visibly off centre. */
void    UI_InkExtent(const char *str, uint8_t scale, uint8_t *left, uint8_t *width);
#endif
/* `str` at scale 1, then spaces to `width` characters, so older, longer text is covered without a clear. */
uint8_t UI_PrintPadded(const char *str, uint8_t x, uint8_t y, uint16_t fg, uint16_t bg, uint8_t width);
#if UI_LANGUAGE == 9
uint8_t UI_PrintPadded12(const char *str, uint8_t x, uint8_t y, uint16_t fg, uint16_t bg, uint8_t width);
#endif
/* A 1-bit icon (src/ui/icons.h, made from assets/icons/): lit pixels in fg, the rest in bg. */
void    UI_DrawIcon(const Icon_t *icon, uint8_t x, uint8_t y, uint16_t fg, uint16_t bg);
/* Format a number as `digits` decimal digits (zero padded) or hex into buf; returns buf. */
char   *UI_FormatDec(char *buf, uint32_t value, uint8_t digits);
char   *UI_FormatHex(char *buf, uint32_t value, uint8_t digits);

#endif
