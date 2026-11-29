/* Open-UV5R-Mini: the mic's samples (10-bit, PA1) made ready to modulate: the steady part taken off, an automatic gain
 * that brings speech to one level, a limit, and the step up to the transmitter's sample rate. No hardware here
 * (tests/voice_host.py). */
#ifndef RADIO_VOICE_H
#define RADIO_VOICE_H

#include <stdint.h>

#define VOICE_RING 512u                  /* samples kept, a power of 2 */
#define VOICE_PEAK 12000                 /* what speech is brought to; the limit is a little above */

typedef struct {
	volatile uint16_t ring[VOICE_RING];
	volatile uint32_t wr;                /* counted up by the sampler only */
	uint32_t rd, frac;                   /* the reader's place: sample, 16.16 part of the next */
	int32_t  dc, env, last, a, b;        /* a, b: the two ready samples around the reader's place */
	uint8_t  on;
} Voice_t;

void VOICE_Reset(Voice_t *v);
static inline void VOICE_Put(Voice_t *v, uint16_t raw) { v->ring[v->wr & (VOICE_RING - 1u)] = raw; v->wr++; }
/* n frames for the transmitter, about `up` of them (4) to one mic sample: the pace follows how full the ring is.
 * Silence until enough is there, and again after the sampler stopped. */
void VOICE_Get(Voice_t *v, int16_t *lr, unsigned n, unsigned up);

#endif
