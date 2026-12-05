/* Open-UV5R-Mini: the pins, the analog input and the clock, for the open app (phase 3b of the app API plan).
 *
 * Apps had no way to use a free pin, sample the receive-audio wire, or ask for the fast clock. All three are the
 * radio's, so the core owns them: this module is the broker, behind SYS_Feature(SYS_FEATURE_IO, IO_FEATURE_REV) and
 * SYS_Feature(SYS_FEATURE_PERF, PERF_FEATURE_REV).
 *
 * Pins: a table of pins the core says are free. **PC6 is the only one measured free so far** (docs/RE-NOTES.md: the
 * receive-audio wire may be soldered to it; IO_BootGuard keeps it an input). Every other pin - the power hold and
 * switch, both PTTs, the flash's select, the BK4819 bus, the LCD, the keypad, and every pin in board.h that is not in
 * the allow table - is refused, whether or not the build uses it. A claimed pin starts as an input with no pulls and
 * no digital input, and goes back to that on release, on leave, on eviction and on the power switch, so no app can
 * leave a pin driving.
 *
 * Analog: only PC6, the wire (driver/wire.c): a 24 kHz stream of the radio chip's audio, written into the app's ring
 * in the interrupt. analog_read is the last sample. The battery is not here: it stays behind BATTERY_*.
 *
 * Clock: PERF_Set has two fixed levels, 0 (the system's own) and 1 (the FM receiver's 160 MHz, what FMRX_ClockFast
 * sets). Level 1 ships refused, because the rate its clock gives the timer is arithmetic (160 MHz / 64), not a
 * measurement (PERF_FAST_MEASURED in io.c turns it on after a radio measurement). With the level on it is also
 * refused while a Bluetooth link is up, while programming, while an update runs and while the wire samples, and the
 * tick rate is set with it (SYSTEM_SetTicksPerSec). Leaving the app, a call or a link takeover puts it back.
 *
 * The broker belongs to the app that is open, as the input and serial claims do: app.c calls IO_Open with that app,
 * IO_Reset when it goes (leave, EXIT, eviction, the power switch, a call taking it, the sleep), and IO_Foreground for
 * a background app's tick, which can neither claim, write, sample nor change the clock. */
#ifndef APP_IO_H
#define APP_IO_H

#include <stdbool.h>
#include <stdint.h>
#include "bsp/ac695n.h"

#define IO_MODE_IN     0u             /* input, no pulls, no digital input: what PC6 must be */
#define IO_MODE_OUT_LO 1u             /* output, driven low */
#define IO_MODE_OUT_HI 2u             /* output, driven high */

typedef struct {
	uint16_t size;
	uint16_t rev;                     /* IO_FEATURE_REV */
	bool     (*pin_claim)(uint8_t pin, uint8_t mode);
	bool     (*pin_read)(uint8_t pin);
	bool     (*pin_write)(uint8_t pin, bool high);
	void     (*pin_release)(uint8_t pin);
	bool     (*analog_stream)(uint8_t pin, uint16_t rate, int16_t *ring, uint32_t n);
	int16_t  (*analog_read)(uint8_t pin);
	void     (*analog_stop)(void);
} IoFeature_t;
#define IO_FEATURE_REV 1u

typedef struct {
	uint16_t size;
	uint16_t rev;                     /* PERF_FEATURE_REV */
	bool     (*set)(uint8_t level);   /* false: that level is not available or not now */
	uint8_t  (*level)(void);
} PerfFeature_t;
#define PERF_FEATURE_REV 1u

void IO_Open(const void *owner);
void IO_BootGuard(void);               /* PC6 input/no-pulls at power-on, before any app */
void IO_Reset(const void *owner);
void IO_Foreground(bool fg);
void IO_LinkTaken(void);              /* programming, an update or the picture has the radio now */

bool IO_Claim(uint8_t pin, uint8_t mode);
bool IO_Read(uint8_t pin);
bool IO_Write(uint8_t pin, bool high);
void IO_Release(uint8_t pin);

bool IO_AnalogStream(uint8_t pin, uint16_t rate, int16_t *ring, uint32_t n);
int16_t IO_AnalogRead(uint8_t pin);
void IO_AnalogStop(void);

bool IO_Conflicting(void);            /* the app holds PC6, the wire or the fast clock (app/rf.c refuses then) */

bool PERF_Set(uint8_t level);
uint8_t PERF_Level(void);

#endif
