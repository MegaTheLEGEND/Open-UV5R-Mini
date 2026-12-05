/* PC test of the serial guard (app/serialguard.c): what stops an app's transmission and what does not.
 *
 * The guard tells an unplugged plug's contact noise (isolated 00/FF) from a cable session. Ported from the owner's
 * 1.0.15-p3 CW build's tests/serialguard_host.c; its cases are kept, and the 40 ms and 500 ms windows are checked
 * from both sides. tests/serialguard_host.py builds and runs this; it is in `make check`. */
#include <stdint.h>
#include <stdio.h>
#include "app/serialguard.h"

static unsigned checks, fails;

static void check(int cond, int line)
{
	checks++;
	if (!cond) {
		printf("FAIL line %u\n", line);
		fails++;
	}
}
#define C(x) check((x) ? 1 : 0, __LINE__)

int main(void)
{
	static const uint8_t noise[3] = { 0, 255, 0 };
	static const char hello[] = "PROGRAMCOLORPROU";   /* this firmware's hello (program.c IDENT) */
	static const uint8_t bang[] = { '!', 'u', 'p', ' ', 'i', 'n', 'f', 'o', '\r', '\n' };
	uint8_t burst[4] = { 0, 255, 0, 255 };

	/* An unplugged plug: isolated 00/FF pairs for five seconds are never a session. */
	SERIALGUARD_Reset();
	C(!SERIALGUARD_Blocked(0));
	for (unsigned t = 0; t < 5000; t += 20) {
		SERIALGUARD_Feed(noise, 3, t);
		C(!SERIALGUARD_Blocked(t));
		C(!SERIALGUARD_Confirmed(t));
	}
	/* Four bytes inside 8 ms are a burst, whatever they are: suspect for 40 ms, not confirmed. */
	SERIALGUARD_Reset();
	SERIALGUARD_Feed(burst, 4, 100);
	C(SERIALGUARD_Blocked(100));
	C(!SERIALGUARD_Confirmed(100));
	C(!SERIALGUARD_Blocked(140));
	C(!SERIALGUARD_Confirmed(140));

	/* A single 00 at the end of a burst still counts as the burst. */
	SERIALGUARD_Reset();
	SERIALGUARD_Feed(noise, 3, 100);
	SERIALGUARD_Feed(noise, 1, 101);
	C(SERIALGUARD_Blocked(101));
	C(!SERIALGUARD_Confirmed(101));
	C(!SERIALGUARD_Blocked(141));

	/* The programming hello, a byte at a time: blocked from the first, confirmed when the last arrives, and the
	 * session lasts 500 ms after that. */
	SERIALGUARD_Reset();
	for (unsigned i = 0; i < 16; i++) {
		SERIALGUARD_Feed((const uint8_t *)hello + i, 1, 100 + i);
		C(SERIALGUARD_Blocked(100 + i));
	}
	C(SERIALGUARD_Confirmed(115));
	C(SERIALGUARD_Confirmed(614));
	C(!SERIALGUARD_Blocked(615));

	/* A monitor command: "!" and two printable characters. */
	SERIALGUARD_Reset();
	SERIALGUARD_Feed(bang, 10, 500);
	C(SERIALGUARD_Confirmed(500));
	C(!SERIALGUARD_Blocked(1000));

	/* "!" alone is only a suspect, and is over 40 ms later; a command that never completes never confirms. */
	SERIALGUARD_Reset();
	SERIALGUARD_Feed(bang, 1, 100);
	C(SERIALGUARD_Blocked(100));
	C(!SERIALGUARD_Confirmed(100));
	C(!SERIALGUARD_Blocked(140));
	SERIALGUARD_Feed(bang + 1, 8, 200);          /* too late: the "!" was dropped at 40 ms of quiet */
	C(!SERIALGUARD_Confirmed(200));

	/* A hello broken by another byte is not one. */
	SERIALGUARD_Reset();
	SERIALGUARD_Feed((const uint8_t *)"PROGRAM", 7, 10);
	SERIALGUARD_Feed((const uint8_t *)"X", 1, 11);
	SERIALGUARD_Feed((const uint8_t *)"COLORPROU", 9, 12);
	C(!SERIALGUARD_Confirmed(20));

	/* The millisecond count wraps: the windows are differences, not comparisons. */
	SERIALGUARD_Reset();
	SERIALGUARD_Feed((const uint8_t *)"!up", 3, UINT32_MAX - 20u);
	C(SERIALGUARD_Confirmed(20));
	C(!SERIALGUARD_Blocked(500));

	/* Nothing fed, nothing suspected. */
	SERIALGUARD_Reset();
	C(!SERIALGUARD_Blocked(0) && !SERIALGUARD_Confirmed(0));

	printf("%u serial guard checks, %u failures\n", checks, fails);
	return fails != 0;
}
