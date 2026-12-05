/* Open-UV5R-Mini: the lights an app may drive (app/light.h). */
#include "app/light.h"
#include "driver/io.h"
#include "driver/st7735s.h"

void LIGHT_Flashlight(bool on) { IO_Lamp(on); }

void LIGHT_Backlight(bool on) { ST7735S_SetBacklight(on); }

void LIGHT_Led(bool red, bool green)
{
	IO_LedTx(red);
	IO_LedRx(green);
}

/* Leave, eviction, a call, sleep or the power switch: nothing an app set stays on. The backlight comes back on so
 * the screen is not left dark; the sleep path turns it off a few lines later, and the radio's own light timer then
 * owns it as usual. */
void LIGHT_Reset(void)
{
	IO_Lamp(false);
	IO_LedTx(false);
	IO_LedRx(false);
	ST7735S_SetBacklight(true);
}
