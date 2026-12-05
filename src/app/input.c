/* Open-UV5R-Mini: the radio's contacts as levels and edges. See app/input.h. */
#include "app/input.h"

static uint32_t s_down;                /* the contacts down now */
static uint32_t s_claim;               /* the ones the open app has */
static uint32_t s_mute;                /* PTT held when an app left: the radio's again only after a let-go */
static uint32_t s_ms;                  /* the system's count of milliseconds, as app.c hands it in */
static uint32_t s_seq;                 /* every edge is numbered, so an app can be told the new ones from the old */
static uint32_t s_since;               /* the last edge from before the app opened */
static const void *s_owner;            /* the app the feature is open for: only it ends its claims */
static bool     s_open, s_fg;          /* an app is open; and whose turn it is (a background app's tick is not) */
static struct { InputEdge_t e; uint32_t seq; } s_ring[INPUT_EDGE_MAX];
static uint8_t  s_head, s_count;

static void edge(uint32_t bits, bool down)
{
	for (uint8_t c = 0; bits; c++, bits >>= 1) {
		if (!(bits & 1u))
			continue;
		s_ring[s_head].e.contact = c;
		s_ring[s_head].e.down = down;
		s_ring[s_head].e.ms = s_ms;
		s_ring[s_head].seq = ++s_seq;
		s_head = (uint8_t)((s_head + 1u) % INPUT_EDGE_MAX);
		if (s_count < INPUT_EDGE_MAX)
			s_count++;
	}
}

void INPUT_Open(const void *owner)
{
	s_owner = owner;
	s_since = s_seq;                   /* the key that opened it is not one of its own edges */
	s_claim = 0;
	s_open = true;
	s_fg = true;
}

void INPUT_Reset(const void *owner)
{
	if (!s_open || owner != s_owner)
		return;                        /* not the app it is open for: another app's contacts stay as they are */
	s_claim = 0;
	s_open = false;
	s_mute = s_down & INPUT_PTT;       /* held now: not the radio's until it goes up */
}

void INPUT_Foreground(bool fg)
{
	s_fg = fg;
}

void INPUT_Tick(uint32_t now_ms, KEY_Code_t held, bool ptt_a, bool ptt_b)
{
	uint32_t now = 0, up;

	s_ms = now_ms;
	if (held != KEY_INVALID && (unsigned)held < 32u)
		now |= INPUT_BIT((unsigned)held);
	if (ptt_a)
		now |= INPUT_BIT(INPUT_PTT_A);
	if (ptt_b)
		now |= INPUT_BIT(INPUT_PTT_B);
	now &= INPUT_ALL;
	edge(now & ~s_down, true);
	up = s_down & ~now;
	edge(up, false);
	s_mute &= ~up;                     /* let go since the app left: the radio may have it again */
	s_down = now;
}

uint32_t INPUT_Down(void)
{
	return s_down;
}

uint8_t INPUT_Edges(InputEdge_t *out, uint8_t max)
{
	uint8_t n = 0;

	if (!s_open || !s_fg)
		return 0;
	while (s_count && s_ring[(uint8_t)((s_head + INPUT_EDGE_MAX - s_count) % INPUT_EDGE_MAX)].seq <= s_since)
		s_count--;                     /* from before the app opened: not its own, and not to be read later */
	while (n < max && n < s_count) {
		out[n] = s_ring[(uint8_t)((s_head + INPUT_EDGE_MAX - s_count + n) % INPUT_EDGE_MAX)].e;
		n++;
	}
	s_count = (uint8_t)(s_count - n);
	return n;
}

bool INPUT_Claim(uint32_t mask)
{
	if (!s_open || !s_fg || (mask & (INPUT_BIT(INPUT_POWER) | INPUT_BIT(KEY_EXIT))))
		return false;                  /* no app of ours is open, or it asks for what is never an app's */
	mask &= INPUT_ALL;
	if (!mask || (mask & s_claim))
		return false;                  /* it is somebody's already (claims are one app's at a time) */
	s_claim |= mask;
	return true;
}

void INPUT_Release(uint32_t mask)
{
	if (!s_open || !s_fg)
		return;                        /* a background app's tick cannot take the open app's contacts away */
	s_claim &= ~mask;
}

bool INPUT_Taken(uint32_t mask)
{
	return (mask & (s_claim | s_mute)) != 0;
}
