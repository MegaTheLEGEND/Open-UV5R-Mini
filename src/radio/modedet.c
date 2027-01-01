// Open-UV5R-Mini: which digital mode is on the channel (modedet.h). Each sync word is matched against the sound summed over one symbol, at symbol distances. A match is a
// squared correlation over a threshold (either way up); two of them a whole number of frames apart name the mode.
#include "radio/modedet.h"

#ifdef MD_TUNE                                           // the PC test changes the limits
#define MD_TABLE static
#else
#define MD_TABLE static const
#endif

typedef struct {
	uint8_t  mode, sps, len;                         // samples a symbol, symbols of the word
	uint8_t  need, hits;                             // squared correlation needed (1/64), words needed in step
	uint16_t frame;                                  // symbols from one sync word to the next
	uint32_t plus, outer;                            // a symbol's sign (1: up) and size (1: 3, 0: 1), the first highest
} Sync_t;

// two-level and outer-symbol words have outer all ones
MD_TABLE Sync_t SYNC[] = {
	{ MD_P25,    5, 24, 34, 2, 864,  0xFB30A0, 0xFFFFFF },
	{ MD_M17,    5,  8, 55, 3, 192,  0x0D,     0xFF },               // a stream frame's
	{ MD_NXDN48, 10, 10, 55, 2, 192, 0x14D,    0x2FD },
	{ MD_NXDN96, 5, 10, 49, 3, 192,  0x14D,    0x2FD },
	{ MD_DPMR,   10, 12, 55, 2, 384, 0xC29,    0xFFF },
	{ MD_YSF,    5, 20, 46, 2, 480,  0x7B5AD,  0xED99B },
	{ MD_DSTAR,  5, 24, 40, 2, 2016, 0xAAB468, 0xFFFFFF },
	{ MD_DMR,    5, 24, 40, 2, 144,  0, 0xFFFFFF },          // DMR's four words: sign_of()
	{ MD_DMR,    5, 24, 40, 2, 144,  0, 0xFFFFFF },
	{ MD_DMR,    5, 24, 40, 2, 144,  0, 0xFFFFFF },
	{ MD_DMR,    5, 24, 40, 2, 144,  0, 0xFFFFFF },
};
#define NSYNC (sizeof SYNC / sizeof SYNC[0])
#define RING 256u

typedef struct {
	int16_t  box5[RING], box10[RING];                // the sound summed over one symbol, ending at that sample
	int16_t  raw[16];
	int32_t  s5, s10;
	uint32_t n;
	uint32_t at[NSYNC][4];                           // the last places each word was seen (sample number), 0: none
	uint8_t  run[NSYNC][4];                          // words in step up to there, and in the top bit which way up
	uint8_t  next[NSYNC];
} State_t;
static State_t *d;

#ifdef MD_TUNE
void MD_Limit(unsigned mode, unsigned need, unsigned hits)
{
	for (unsigned i = 0; i < sizeof SYNC / sizeof SYNC[0]; i++)
		if (SYNC[i].mode == mode)
			SYNC[i].need = (uint8_t)need, SYNC[i].hits = (uint8_t)hits;
}
#endif

unsigned MD_Size(void) { return sizeof(State_t); }

void MD_Start(void *room)
{
	d = room;
	for (unsigned i = 0; i < sizeof *d; i++)
		((uint8_t *)d)[i] = 0;
}

// DMR's words are outer symbols only: 48 bits, a dibit 01 is up, 11 down, so the sign is each dibit's top bit, turned
static uint32_t sign_of(unsigned i)
{
	static const uint8_t W[4][6] = { { 0x75, 0x5F, 0xD7, 0xDF, 0x75, 0xF7 }, { 0x7F, 0x7D, 0x5D, 0xD5, 0x7D, 0xFD },
	                                 { 0x5D, 0x57, 0x7F, 0x77, 0x57, 0xFF }, { 0x7D, 0xFF, 0xD5, 0xF5, 0x5D, 0x5F } };
	uint32_t p = 0;

	if (SYNC[i].mode != MD_DMR)
		return SYNC[i].plus;
	const uint8_t *w = W[i - (NSYNC - 4u)];
	for (unsigned k = 0; k < 24u; k++)
		p = p << 1 | ((w[k >> 2] >> (7u - 2u * (k & 3u)) & 1u) ^ 1u);
	return p;
}

// The newest 24 sums of one symbol length, with their running totals from the newest back: one window for all the words.
typedef struct { int32_t x[24], sum[25], sq[25]; } Win_t;

static void window(Win_t *v, const int16_t *box, unsigned sps)
{
	v->sum[0] = v->sq[0] = 0;
	for (unsigned k = 0; k < 24u; k++) {                 // x[0] the newest
		const int32_t y = box[(d->n - k * sps) % RING] >> 3;
		v->x[k] = y;
		v->sum[k + 1] = v->sum[k] + y;
		v->sq[k + 1] = v->sq[k] + y * y;
	}
}

// both without their means, so a carrier off frequency does not count. 0: no; else 1, or 2 for upside down
static unsigned match(const Sync_t *w, uint32_t plus, const Win_t *v)
{
	const int32_t len = w->len, spread = len * v->sq[len] - v->sum[len] * v->sum[len];
	int32_t s = 0, rsum = 0, ref = 0;

	if (spread < 64 * len)
		return 0;
	for (unsigned k = 0; k < w->len; k++) {
		const int32_t r = (w->outer >> k & 1u ? 3 : 1) * (plus >> k & 1u ? 1 : -1);
		s += v->x[k] * r;
		rsum += r;
		ref += r * r;
	}
	const int64_t c = (int64_t)len * s - (int64_t)v->sum[len] * rsum;
	if (64 * c * c < (int64_t)w->need * spread * (len * ref - rsum * rsum))
		return 0;
	return c < 0 ? 2u : 1u;
}

unsigned MD_Push(const int16_t *x, uint32_t n)
{
	while (n--) {
		const int32_t v = *x++ >> 2;

		d->s5 += v - d->raw[(d->n - 5u) & 15u];
		d->s10 += v - d->raw[(d->n - 10u) & 15u];
		d->raw[d->n & 15u] = (int16_t)v;
		d->box5[d->n % RING] = (int16_t)(d->s5 >> 1);
		d->box10[d->n % RING] = (int16_t)(d->s10 >> 2);
		if (d->n > RING && !(d->n & 1u)) {             // every second sample is close enough
			Win_t win[2];
			window(&win[0], d->box5, 5);
			window(&win[1], d->box10, 10);
			for (unsigned i = 0; i < NSYNC; i++) {
				const Sync_t *w = &SYNC[i];
				const unsigned q = match(w, sign_of(i), &win[w->sps == 10u]);
				if (!q)
					continue;
				const uint32_t frame = (uint32_t)w->frame * w->sps, up = q - 1u;
				unsigned run = 1, j = 0;
				for (; j < 4u; j++) {
					const uint32_t gap = d->n - d->at[i][j];
					if (!d->at[i][j])
						continue;
					if (gap <= 2u * w->sps)
						break;                       // the same word again
					// in step: a whole number of frames ago (DMR's words are up to 12 bursts apart), the same way up
					const uint32_t k = (gap + frame / 2u) / frame, most = w->mode == MD_DMR ? 12u : 2u;
					const uint32_t off = gap > k * frame ? gap - k * frame : k * frame - gap;
					if (k >= 1u && k <= most && off <= w->sps && (w->mode == MD_DMR || d->run[i][j] >> 7 == up)
					    && (d->run[i][j] & 127u) + 1u > run)
						run = (d->run[i][j] & 127u) + 1u;
				}
				if (j < 4u)
					continue;
				if (run >= w->hits) {
					d->n++;
					return w->mode;
				}
				d->at[i][d->next[i]] = d->n;
				d->run[i][d->next[i]] = (uint8_t)(run | up << 7);
				d->next[i] = (uint8_t)((d->next[i] + 1u) & 3u);
			}
		}
		d->n++;
	}
	return MD_NONE;
}
