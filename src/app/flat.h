/* Open-UV5R-Mini: the battery is empty.
 *
 * The firmware can't switch the radio off while the power switch is on: the switch holds the power as the latch (PB10) does (tried on a
 * radio, docs/RE-NOTES.md). So at FLAT_MV everything that can be is turned off, the CPU stops between looks, and the latch is
 * let go: the switch then cuts the power by itself, whatever the firmware does. A key or PTT shows why the screen is dark. With the
 * battery at FLAT_BACK_MV again (the charger) the radio restarts. app.c counts and asks (flat_tick). */
#ifndef APP_FLAT_H
#define APP_FLAT_H

#include <stdint.h>

#define FLAT_MV      6000u               /* two cells at 3.0 V; stock's first threshold (0 %) is 6.09 V on the radio looked at */
#define FLAT_MIN_MV  4000u               /* less isn't a battery that could run the radio: no reading, or a bench supply */
#define FLAT_BACK_MV 6400u               /* the voltage recovers by itself when nothing draws current any more: well above that */

/* The rest is off already (app.c): the screen, the amplifier, the LEDs, the receiver, Bluetooth, and settings are saved. Does not return */
void FLAT_Run(void) __attribute__((noreturn));

#endif
