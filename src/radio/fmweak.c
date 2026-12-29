/* Open-UV5R-Mini: weak broadcast FM stations. See radio/fmweak.h. */
#include "radio/fmweak.h"

#if defined(__PI32V2__)
#define RAMFUNC __attribute__((section(".ramfunc.fmweak")))
#else
#define RAMFUNC
#endif

#define LIMIT   16000                    /* 93 kHz of deviation (51,472 is half a turn a sample): a station stays under 75 */
#define STRONG  5000u                    /* under this no clicks are left to limit */
#define GOOD    12000u                   /* the noise where the changes start and where they are all in */
#define BAD     45000u
#define TREBLE  140                      /* of 256: how far the two treble filters go (about 2.8 kHz together) */
#define QUIET   160                      /* of 256: how much of the level goes */

static struct {
	uint32_t noise;                      /* the mean 4th difference, times 256 */
	int32_t  level;                      /* 0..256 */
	int32_t  l1, l2, r1, r2;             /* the treble filters, times 16 */
} s_w;

void FMWEAK_Reset(void)
{
	s_w.noise = 0;
	s_w.level = 0;
	s_w.l1 = s_w.l2 = s_w.r1 = s_w.r2 = 0;
}

uint32_t FMWEAK_Level(void) { return (uint32_t)s_w.level; }

static inline __attribute__((always_inline)) int32_t limit(int32_t v)
{
	v = v > LIMIT ? LIMIT : v;
	return v < -LIMIT ? -LIMIT : v;
}

RAMFUNC void FMWEAK_In(int32_t *x)
{
	uint32_t sum = 0, n;

	for (uint32_t i = 0; i < FMWEAK_RAW; i += 8u) {      /* 64 places are enough for the mean */
		int32_t d = x[i] + x[i + 4u] - 4 * (x[i + 1u] + x[i + 3u]) + 6 * x[i + 2u];
		sum += (uint32_t)(d < 0 ? -d : d) >> 2;
	}
	n = sum >> 4;                        /* the block's mean */
	s_w.noise += n - (s_w.noise >> 8);   /* over 256 blocks, 0.2 s */
	n = s_w.noise >> 8;
	s_w.level = n <= GOOD ? 0 : n >= BAD ? 256 : (int32_t)((n - GOOD) * 256u / (BAD - GOOD));
	if (n < STRONG)
		return;
	for (uint32_t i = 0; i < FMWEAK_RAW; i += 4u) {      /* four at a time: this is 600,000 samples a second */
		x[i] = limit(x[i]);
		x[i + 1u] = limit(x[i + 1u]);
		x[i + 2u] = limit(x[i + 2u]);
		x[i + 3u] = limit(x[i + 3u]);
	}
}

RAMFUNC void FMWEAK_Out(int16_t *lr)
{
	int32_t w = s_w.level, side, a, g, l1, l2, r1, r2;

	if (!w) {                            /* a good station: as it came; the filters follow, so they start without a click */
		s_w.l1 = s_w.l2 = lr[2u * FMWEAK_FRAMES - 2u] * 16;
		s_w.r1 = s_w.r2 = lr[2u * FMWEAK_FRAMES - 1u] * 16;
		return;
	}
	side = w >= 64 ? 0 : 256 - 4 * w;    /* mono first */
	a = 256 - ((w < 128 ? 2 * w : 256) * TREBLE >> 8);   /* then the treble, all of it halfway */
	g = 256 - (w * QUIET >> 8);
	l1 = s_w.l1, l2 = s_w.l2, r1 = s_w.r1, r2 = s_w.r2;
	for (uint32_t i = 0; i < 2u * FMWEAK_FRAMES; i += 2u) {
		int32_t m = (lr[i] + lr[i + 1u]) * 8, s = (lr[i] - lr[i + 1u]) * 8 * side >> 8;

		l1 += (m + s - l1) * a >> 8;
		l2 += (l1 - l2) * a >> 8;
		r1 += (m - s - r1) * a >> 8;
		r2 += (r1 - r2) * a >> 8;
		lr[i] = (int16_t)(l2 * g >> 12);
		lr[i + 1u] = (int16_t)(r2 * g >> 12);
	}
	s_w.l1 = l1, s_w.l2 = l2, s_w.r1 = r1, s_w.r2 = r2;
}
