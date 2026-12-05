/* PC test of the serial session (app/serial.c): the table an app is handed, and the core's side of it
 * (tests/serial_session_host.py builds and runs it).
 *
 * What it asserts:
 *  - no app open: claim false, read 0, write 0; a claim clears what came before it; bytes fed with nothing claimed
 *    are dropped, not kept;
 *  - the app that opened it claims once, reads what it was fed in order, writes through UART_Send, and releases;
 *  - an update or a programming session is refused; programming taking the link ends the claim at once;
 *  - only the app the feature is open for ends its own claim, and a background app has nothing to claim, read or
 *    write;
 *  - the ring keeps the newest SERIAL_RING bytes when more come in;
 *  - the layout an app reads is pinned, and the table is the one SYS_Feature hands out (the release step wrote it). */
#include <stdio.h>
#include <stddef.h>
#include "app/serial.h"

static int fails;
static int s_app;                      /* the app the feature is open for */
static bool s_upd, s_prog, s_remset, s_ready = true;   /* the refusals, and the cable path */

static void ok(bool cond, const char *what)
{
	printf("%s %s\n", cond ? "ok  " : "FAIL", what);
	if (!cond)
		fails++;
}

/* the firmware's own: app/updater.c and app/program.c (here the switch a case flips) */
bool UPD_Busy(void) { return s_upd; }
bool PROGRAM_Busy(void) { return s_prog; }
bool PROGRAM_Ready(void) { return s_ready; }
bool REMSET_Busy(void) { return s_remset; }

/* the cable, captured */
static uint8_t s_sent[512];
static unsigned s_sent_n;

void UART_Send(const uint8_t *data, uint32_t len)
{
	for (uint32_t i = 0; i < len && s_sent_n < sizeof s_sent; i++)
		s_sent[s_sent_n++] = data[i];
}

int main(void)
{
	uint8_t b[300], out[300];
	static const uint8_t two[] = { 'A', 'B' };

	/* no app open */
	ok(!SERIAL_Claim(), "no app open: nothing to claim");
	ok(SERIAL_Read(out, sizeof out) == 0, "and nothing to read");
	ok(SERIAL_Write(two, 2) == 0, "and nothing to write");
	SERIAL_Feed(two, 2);
	SERIAL_Open(&s_app);
	ok(SERIAL_Read(out, sizeof out) == 0, "a new app starts with nothing: the bytes from before are dropped");

	/* the session */
	ok(SERIAL_Claim(), "the open app claims the cable");
	ok(!SERIAL_Claim(), "and a second claim is refused");
	SERIAL_Feed(two, 2);
	SERIAL_Feed((const uint8_t *)"CDE", 3);
	ok(SERIAL_Read(out, 3) == 3 && out[0] == 'A' && out[1] == 'B' && out[2] == 'C', "fed in order, read in order");
	ok(SERIAL_Read(out, sizeof out) == 2 && out[0] == 'D' && out[1] == 'E', "and the rest in the next read");
	ok(SERIAL_Read(out, sizeof out) == 0, "then nothing");
	ok(SERIAL_Write(two, 2) == 2 && s_sent_n == 2 && s_sent[0] == 'A' && s_sent[1] == 'B',
	   "a write goes out over the cable");
	ok(SERIAL_Write(0, 2) == 0 && SERIAL_Write(two, 0) == 0, "nothing to send: nothing sent");
	s_upd = true;
	ok(SERIAL_Write(two, 2) == 0, "an update coming in: a write is refused, not queued");
	s_upd = false;
	s_remset = true;
	ok(SERIAL_Write(two, 2) == 0, "the remote's picture coming in: a write is refused");
	s_remset = false;

	/* released, and one app's end is not another's */
	SERIAL_Open(&s_app);                /* claims from before end */
	ok(!SERIAL_Claimed(), "opening an app ends the claims from before");
	ok(SERIAL_Claim(), "and it can claim again");
	SERIAL_Reset(&fails);               /* another app's eviction */
	ok(SERIAL_Claimed(), "another app's end leaves this one's claim alone");
	SERIAL_Feed(two, 2);
	SERIAL_Reset(&s_app);
	ok(!SERIAL_Claimed(), "its own end releases the cable");
	ok(SERIAL_Read(out, sizeof out) == 0, "and the bytes it never read are not kept for the next one");
	ok(!SERIAL_Claim(), "it has gone: nothing to claim");

	/* programming and updates come first */
	SERIAL_Open(&s_app);
	s_upd = true;
	ok(!SERIAL_Claim(), "an update coming in: a claim is refused");
	s_upd = false;
	s_remset = true;
	ok(!SERIAL_Claim(), "the remote's picture coming in: a claim is refused");
	s_remset = false;
	s_prog = true;
	ok(!SERIAL_Claim(), "a programming session: a claim is refused");
	s_prog = false;
	s_ready = false;
	ok(!SERIAL_Claim(), "a build without the cable path (or with the flash check failed): refused");
	s_ready = true;
	ok(SERIAL_Claim(), "neither: the claim goes");
	SERIAL_Feed(two, 2);
	SERIAL_LinkTaken();                 /* the CHIRP hello */
	ok(!SERIAL_Claimed(), "programming takes the link: the claim ends");
	ok(SERIAL_Read(out, sizeof out) == 0, "and none of programming's bytes are the app's");
	ok(SERIAL_Write(two, 2) == 0, "nor can it write into the session");
	ok(SERIAL_Claim(), "and once programming is done it may claim again");

	/* another app's background tick is not the link (the open app's claim is its own until it goes) */
	SERIAL_Foreground(false);
	ok(SERIAL_Claimed(), "a background tick does not end the open app's claim");
	ok(!SERIAL_Claim(), "and it cannot claim for itself");
	ok(SERIAL_Read(out, sizeof out) == 0 && SERIAL_Write(two, 2) == 0, "nor read or write");
	SERIAL_Feed(two, 2);                 /* the cable's bytes are still the open app's */
	SERIAL_Release();                    /* and a background tick cannot release them */
	ok(SERIAL_Claimed(), "nor release them");
	SERIAL_Foreground(true);
	ok(SERIAL_Read(out, sizeof out) == 2, "what came meanwhile is the open app's");
	SERIAL_Release();
	ok(!SERIAL_Claimed(), "release gives the cable back");

	/* the ring keeps the newest bytes */
	for (int i = 0; i < 300; i++)
		b[i] = (uint8_t)i;
	ok(SERIAL_Claim(), "claiming again");
	SERIAL_Feed(b, 300);
	ok(SERIAL_Read(out, sizeof out) == SERIAL_RING && out[0] == 44 && out[SERIAL_RING - 1] == 43,
	   "more than SERIAL_RING bytes arrive: the oldest go, the newest are read");

	/* the layout, and the table the system hands out */
	ok(offsetof(SerialFeature_t, size) == 0 && offsetof(SerialFeature_t, rev) == 2,
	   "size first, then the revision: SYS_Feature reads them without knowing the table");
	ok(sizeof(void *) != 4 || sizeof(SerialFeature_t) == 20, "the table an app sees is 20 bytes where it runs");

	printf(fails ? "FAIL: %d\n" : "all ok\n", fails);
	return fails != 0;
}
