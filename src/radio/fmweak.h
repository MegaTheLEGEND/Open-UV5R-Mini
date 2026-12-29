/* Open-UV5R-Mini: broadcast FM from a weak station made easier to listen to. The limiter goes before JieLi's demodulator, the rest
 * after it, both in the FM interrupt (platform/jl_sdk/fmrx.c).
 *
 * How weak it is comes from the noise above the station's own sound (the 4th difference of the raw samples: nothing a
 * station sends is up there). On one NRF radio's raw captures (2026-11-26) its mean was about 8,700 on a good local
 * station, 22,000 on a weak one and 58,000 where there was none. As it rises: the clicks are limited, stereo
 * goes to mono, the treble is turned down and then the level. */
#ifndef RADIO_FMWEAK_H
#define RADIO_FMWEAK_H

#include <stdint.h>

#define FMWEAK_RAW    512u               /* raw samples a block */
#define FMWEAK_FRAMES 32u                /* left and right pairs a block, 37,500 a second */

void     FMWEAK_Reset(void);             /* a new station: as a good one until it is measured */
void     FMWEAK_In(int32_t *x);          /* a block of raw samples: measured, then limited where it is */
void     FMWEAK_Out(int16_t *lr);        /* the block's sound, changed where it is */
uint32_t FMWEAK_Level(void);             /* 0 a good station ... 256 noise only */

#endif
