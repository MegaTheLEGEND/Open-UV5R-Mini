/* Open-UV5R-Mini: the radio's contacts as levels and edges. See app/input.h. */
#include "app/input.h"

static uint32_t s_down;                /* the contacts down now */
static uint32_t s_claim;               /* the ones an app has */
static uint32_t s_mute;                /* PTT held when an app left: the radio's again only after a let-go */
static InputEdge_t s_edge[INPUT_EDGE_MAX];
static uint8_t  s_head, s_count;
static uint32_t s_ms;                  /* the system's count of milliseconds, for the edges */

static void edge(uint32_t bits, bool down)
{
	for (uint8_t c = 0; bits; c++, bits >>= 1) {
		if (!(bits & 1u))
			continue;
		s_edge[s_head].contact = c;
		s_edge[s_head].down = down;
		s_edge[s_head].ms = s_ms;
		s_head = (uint8_t)((s_head + 1u) % INPUT_EDGE_MAX);
		if (s_count < INPUT_EDGE_MAX)
			s_count++;
	}
}

void INPUT_Tick(uint32_t ms, KEY_Code_t held, bool ptt_a, bool ptt_b)
{
	uint32_t now = 0, up;

	s_ms += ms;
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
	uint8_t n = s_count < max ? s_count : max;

	for (uint8_t i = 0; i < n; i++)
		out[i] = s_edge[(uint8_t)((s_head + INPUT_EDGE_MAX - s_count + i) % INPUT_EDGE_MAX)];
	s_count = (uint8_t)(s_count - n);
	return n;
}

bool INPUT_Claim(uint32_t mask)
{
	if (mask & (INPUT_BIT(INPUT_POWER) | INPUT_BIT(KEY_EXIT)))
		return false;                  /* never an app's: the power switch, and the way out */
	mask &= INPUT_ALL;
	if (!mask || (mask & s_claim))
		return false;                  /* it is somebody's already (claims are one app's at a time) */
	s_claim |= mask;
	return true;
}

void INPUT_Release(uint32_t mask)
{
	s_claim &= ~mask;
}

bool INPUT_Taken(uint32_t mask)
{
	return (mask & (s_claim | s_mute)) != 0;
}

void INPUT_Reset(void)
{
	s_claim = 0;
	s_mute = s_down & INPUT_PTT;       /* held now: not the radio's until it goes up */
}
