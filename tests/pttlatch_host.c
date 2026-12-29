/* PTT LATCH (src/app/pttlatch.h): a tap latches, the next press ends it, a long press works as ever, nothing latches without a
 * transmission or with the setting off, and a latched one ends by itself. */
#include <stdio.h>
#include "app/pttlatch.h"

static int bad;
static void ok(bool v, const char *what) { printf("%s %s\n", v ? "ok  " : "FAIL", what); bad += !v; }
static PttLatch_t l;
static uint8_t run(bool on, uint8_t ptt, bool tx, unsigned ms) { uint8_t r = 0; for (unsigned t = 0; t < ms; t += 5) r = PTTLATCH_Tick(&l, on, ptt, tx, 5); return r; }

int main(void)
{
	ok(run(true, 1, true, 200) == 1, "pressed: transmits");
	ok(run(true, 0, true, 60000) == 1 && PTTLATCH_On(&l), "let go after 0.2 s: goes on, a minute too");
	ok(run(true, 1, true, 5) == 0, "pressed again: ends at once");
	ok(run(true, 1, false, 5000) == 0, "and that press does not transmit again");
	ok(run(true, 0, false, 50) == 0 && run(true, 1, true, 50) == 1, "the press after it does");
	ok(run(true, 1, true, 1000) == 1 && run(true, 0, true, 5) == 0, "held for a second: ends when let go");
	run(true, 2, true, 100);
	ok(run(true, 0, true, 100) == 2, "PTT-B latches as PTT-B");
	ok(run(true, 1, true, 50) == 0 && run(true, 0, false, 50) == 0, "PTT-A ends that too");
	run(true, 1, false, 100);
	ok(run(true, 0, false, 5) == 0, "refused (busy, out of band): nothing to latch");
	run(true, 1, true, 100); run(true, 0, true, 100);
	ok(run(true, 0, false, 5) == 0 && run(true, 0, true, 5) == 0, "TX TIMEOUT ended it: over");
	run(true, 1, true, 100);
	ok(run(true, 0, true, PTTLATCH_MAX_MS - 100u) == 1 && run(true, 0, true, 200) == 0, "without one: three minutes at most");
	run(false, 1, true, 100);
	ok(run(false, 0, true, 5) == 0, "switched off: ends when let go");
	run(true, 1, true, 100); run(true, 0, true, 100);
	ok(run(false, 0, true, 5) == 0, "switched off while latched: ends");
	printf(bad ? "pttlatch_host: %d FAILED\n" : "pttlatch_host: all passed\n", bad);
	return bad != 0;
}
