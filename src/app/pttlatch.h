/* Open-UV5R-Mini: PTT LATCH (issue 283): a short tap of PTT keeps the radio transmitting, the next press ends it. A longer
 * press works as ever. A bumped button would otherwise stay on the air, so without a TX TIMEOUT set a latched
 * transmission ends after three minutes. Only the logic, for the PC test: app.c hands it the debounced contacts. */
#ifndef APP_PTTLATCH_H
#define APP_PTTLATCH_H

#include <stdbool.h>
#include <stdint.h>

#define PTTLATCH_TAP_MS 400u
#define PTTLATCH_MAX_MS 180000u

typedef struct {                         /* 4 bytes: the RAM is full */
	uint32_t state : 2;              /* 0 up, 1 held by hand, 2 latched, 3 the press that ended it (or one too long): until let go */
	uint32_t ptt : 2;                /* which: bit 0 PTT-A, bit 1 PTT-B */
	uint32_t ms : 28;
} PttLatch_t;

/* The PTTs as the radio sees them. ptt: the contacts now; tx: the radio is transmitting (as of the last tick) */
static inline uint8_t PTTLATCH_Tick(PttLatch_t *l, bool on, uint8_t ptt, bool tx, uint32_t tick_ms)
{
	switch (l->state) {
	case 0:
		if (!ptt)
			return 0;
		l->state = 1;
		l->ptt = ptt & 3u;
		l->ms = 0;
		return ptt;
	case 1:
		l->ms += l->ms < PTTLATCH_MAX_MS ? tick_ms : 0;
		if (ptt)
			return ptt;
		if (on && tx && l->ms < PTTLATCH_TAP_MS) {
			l->state = 2;
			l->ms = 0;
			return (uint8_t)l->ptt;
		}
		break;
	case 2:
		l->ms += tick_ms;
		if (ptt) {
			l->state = 3;
			return 0;
		}
		if (on && tx && l->ms < PTTLATCH_MAX_MS)
			return (uint8_t)l->ptt;
		break;
	default:
		if (ptt)
			return 0;
	}
	l->state = 0;
	return 0;
}

static inline bool PTTLATCH_On(const PttLatch_t *l) { return l->state == 2; }

#endif
