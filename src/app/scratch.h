/* Open-UV5R-Mini: 16 KB of RAM for one job at a time: the cable update mode's loader (core), a patch or a module being
 * received and checked (app/updater.c), the sub-GHz capture, what big apps keep while open. */
#ifndef APP_SCRATCH_H
#define APP_SCRATCH_H

#include <stdint.h>

#define SCRATCH_LEN 0x4000u
extern uint8_t gScratch[SCRATCH_LEN];
uint8_t *SCRATCH_Get(uint32_t *len);     /* for the apps */

#endif
