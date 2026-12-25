/* Open-UV5R-Mini: cable bytes against contact noise. See app/serialguard.h.
 *
 * Ported from the owner's 1.0.15-p3 CW build (src/app/serialguard.c there); the logic is unchanged, the comments and
 * names follow this tree. No allocation, no I/O: the caller hands it the bytes and the millisecond count.
 *
 * Its state is 16 bytes in .ram2: the image has no free .bss. */
#include "app/serialguard.h"
#include "section.h"

typedef struct {
	uint32_t suspect, valid, burst;
	uint8_t  count, hello, bang, bits;     /* bits: SEEN and QUALIFIED */
} Guard_t;

#define G_SEEN 1u
#define G_QUAL 2u

static Guard_t G SECTION(".ram2.serialguard");

void SERIALGUARD_Reset(void)
{
	G = (Guard_t){0};
}

void SERIALGUARD_Feed(const uint8_t *p, unsigned n, uint32_t now)
{
	static const uint8_t hello[] = "PROGRAMCOLORPROU";

	if (!n)
		return;
	if (!G.count || now - G.burst > 8u) {          /* a new burst: the count starts over */
		G.count = 0;
		G.burst = now;
	}
	if ((G.bits & G_SEEN) && now - G.suspect > 40u) /* 40 ms of quiet: no half-read command stays */
		G.hello = G.bang = 0;
	for (unsigned i = 0; i < n; i++) {
		uint8_t c = p[i];

		if (G.count < 255u)
			G.count++;
		if ((c != 0 && c != 255u) || G.count >= 4u) {
			G.suspect = now;
			G.bits |= G_SEEN;
		}
		if ((G.bits & G_QUAL) && now - G.valid < 500u)
			G.valid = now;                 /* the session is still going */
		/* Qualify a command candidate before dispatch; even unknown commands inhibit. */
		if (G.bang && c >= 32u && c < 127u) {
			if (G.bang < 3u)
				G.bang++;
			if (G.bang == 3u) {
				G.valid = now;
				G.bits |= G_QUAL;
			}
		} else
			G.bang = c == '!' ? 1u : 0u;
		G.hello = c == hello[G.hello] ? (uint8_t)(G.hello + 1u) : (uint8_t)(c == hello[0]);
		if (G.hello == sizeof hello - 1u) {
			G.valid = now;
			G.bits |= G_QUAL;
			G.hello = 0;
		}
	}
}

bool SERIALGUARD_Confirmed(uint32_t now) { return (G.bits & G_QUAL) && now - G.valid < 500u; }

bool SERIALGUARD_Blocked(uint32_t now)
{
	return SERIALGUARD_Confirmed(now) || ((G.bits & G_SEEN) && now - G.suspect < 40u);
}
