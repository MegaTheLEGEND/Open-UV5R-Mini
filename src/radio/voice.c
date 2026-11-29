/* Open-UV5R-Mini: the mic's samples made ready to modulate. See radio/voice.h. */
#include "radio/voice.h"

#define FLOOR (32 << 6)                  /* the gain never goes above what this level needs: silence stays quiet */
#define LIMIT 15000

void VOICE_Reset(Voice_t *v)
{
	v->wr = v->rd = v->frac = 0;
	v->dc = -1;
	v->env = FLOOR;
	v->last = v->a = v->b = 0;
	v->on = 0;
}

static int32_t ready(Voice_t *v, uint16_t raw)
{
	int32_t x = (int32_t)(raw & 0x3FFu) << 6, y, p, out;

	if (v->dc < 0)
		v->dc = x << 8;
	v->dc += ((x << 8) - v->dc) >> 4;    /* below about 110 Hz: gone */
	y = x - (v->dc >> 8);
	out = (y + v->last) / 2;             /* the top of the band, where the steps of the sampler are */
	v->last = y;
	p = out < 0 ? -out : out;
	if (p > v->env)
		v->env += (p - v->env + 3) >> 2;
	else if (v->env > FLOOR)
		v->env -= (v->env >> 12) + 1;    /* about 0.4 s */
	out = out * (int32_t)(VOICE_PEAK * 16 / v->env) / 16;
	return out > LIMIT ? LIMIT : out < -LIMIT ? -LIMIT : out;
}

void VOICE_Get(Voice_t *v, int16_t *lr, unsigned n, unsigned up)
{
	uint32_t have = v->wr - v->rd, want = VOICE_RING / 4u, step;

	if (have > VOICE_RING - 32u) {       /* the reader was away: the newest */
		v->rd = v->wr - want;
		have = want;
	}
	if (!v->on && have >= want)
		v->on = 1;
	step = 65536u / up;
	step = (uint32_t)((int32_t)step + (int32_t)(have - want) * 16);   /* a full ring is read a little faster */
	for (unsigned i = 0; i < n; i++) {
		int32_t s = 0;
		if (v->on) {
			v->frac += step;
			while (v->frac >= 65536u) {
				if (v->rd == v->wr) {            /* nothing left: wait for it to fill again */
					v->on = 0;
					v->frac = 0;
					break;
				}
				v->frac -= 65536u;
				v->a = v->b;
				v->b = ready(v, v->ring[v->rd & (VOICE_RING - 1u)]);
				v->rd++;
			}
			if (v->on)
				s = v->a + (((v->b - v->a) * (int32_t)(v->frac >> 4)) >> 12);
		}
		lr[2u * i] = lr[2u * i + 1u] = (int16_t)s;
	}
}
