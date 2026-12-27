/* Open-UV5R-Mini: ST7735S 128x128 RGB565 LCD. */
#ifndef DRIVER_ST7735S_H
#define DRIVER_ST7735S_H

#include <stdbool.h>
#include <stdint.h>

#define LCD_WIDTH  128
#define LCD_HEIGHT 128

#define RGB565(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))

void ST7735S_Init(void);
void ST7735S_SetBacklight(bool on);
/* While on, ST7735S_Init leaves the backlight off (power-on starts the LCD up to three times: one light, with the
 * picture, instead of 2-3 flashes; Sean, 2026-11-27). */
void ST7735S_KeepDark(bool on);
void ST7735S_Sleep(bool on);       /* panel off and asleep / awake again (blocks 120 ms); a call that changes nothing does nothing */
/* While held, nothing goes to the panel: the draw calls still run, and the remote control's text and picture (app/monitor.h,
 * app/monpic.h) still see them, but no byte is sent. The main loop holds it while the backlight is off. After the hold the
 * panel shows what it showed before, so the caller draws everything again. Not in the core (its screen is always sent). */
void ST7735S_Hold(bool on);
bool ST7735S_Held(void);           /* held, or asleep */
void ST7735S_FillRect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint16_t color);
void ST7735S_SetWindow(uint8_t x, uint8_t y, uint8_t w, uint8_t h);
void ST7735S_PushPixel(uint16_t color);
void ST7735S_End(void);            /* after the pixels of a window: send what is left, CS high */
bool ST7735S_HardwareSpi(void);    /* SPI1 with DMA is in use (else bit-banged) */

#endif
