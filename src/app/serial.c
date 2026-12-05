/* Open-UV5R-Mini: the programming cable as a session for the open app. See app/serial.h. */
#include "app/serial.h"
#include "app/program.h"
#include "app/remset.h"
#include "app/updater.h"
#include "driver/uart.h"

static uint8_t  s_ring[SERIAL_RING];
static uint16_t s_head, s_count;       /* the oldest byte and how many are waiting */
static bool     s_claim;               /* the open app has the link */
static bool     s_open, s_fg;          /* an app is open; and whose turn it is (a background app's tick is not) */
static const void *s_owner;            /* the app the feature is open for: only it ends its claim */

void SERIAL_Open(const void *owner)
{
	s_owner = owner;
	s_claim = false;
	s_open = true;
	s_fg = true;
	s_head = s_count = 0;             /* bytes from before it opened are nobody's */
}

void SERIAL_Reset(const void *owner)
{
	if (!s_open || owner != s_owner)
		return;                        /* not the app it is open for: another app's session stays as it is */
	s_claim = false;
	s_open = false;
	s_head = s_count = 0;
}

void SERIAL_Foreground(bool fg)
{
	s_fg = fg;                        /* whose tick it is: not the claim's (that is the owner's, SERIAL_Reset) */
}

void SERIAL_LinkTaken(void)
{
	s_claim = false;                  /* programming or an update has the cable: the app's session ends */
	s_head = s_count = 0;
}

void SERIAL_Feed(const uint8_t *data, uint16_t len)
{
	if (!s_claim || !data)
		return;                        /* nobody claimed it: the bytes are dropped, not kept for later */
	for (uint16_t i = 0; i < len; i++) {
		if (s_count == SERIAL_RING) {
			s_head = (uint16_t)((s_head + 1u) % SERIAL_RING);
			s_count--;
		}
		s_ring[(uint16_t)((s_head + s_count) % SERIAL_RING)] = data[i];
		s_count++;
	}
}

bool SERIAL_Claimed(void)
{
	return s_claim;
}

/* The link is somebody else's: an update coming in, the remote's picture, or a programming session. Both the claim and
 * every write check it, so a session cannot slip a byte into one of them between two ticks of the main loop. */
static bool link_busy(void)
{
	return UPD_Busy() || REMSET_Busy() || PROGRAM_Busy();
}

bool SERIAL_Claim(void)
{
	if (!s_open || !s_fg || s_claim)
		return false;                  /* no app of ours is open, or the link is somebody's already */
	if (!PROGRAM_Ready())
		return false;                  /* no cable path in this build, or the flash check failed (app/program.c) */
	if (link_busy())
		return false;                  /* programming and updates come first: never a second path to the flash */
	s_claim = true;
	s_head = s_count = 0;              /* the session starts now: not with what came before */
	return true;
}

uint16_t SERIAL_Read(uint8_t *out, uint16_t max)
{
	uint16_t n = 0;

	if (!s_claim || !s_fg || !out)
		return 0;                      /* a background app's tick reads nothing */
	while (n < max && n < s_count) {
		out[n++] = s_ring[s_head];
		s_head = (uint16_t)((s_head + 1u) % SERIAL_RING);
	}
	s_count = (uint16_t)(s_count - n);
	return n;
}

uint16_t SERIAL_Write(const uint8_t *data, uint16_t len)
{
	if (!s_claim || !s_fg || !data || !len)
		return 0;
	if (link_busy())
		return 0;                      /* the update or the picture has the link: not a byte of the app's */
	UART_Send(data, len);
	return len;
}

void SERIAL_Release(void)
{
	if (s_open && s_fg)
		s_claim = false;               /* a background app's tick cannot take the open app's session away */
}
