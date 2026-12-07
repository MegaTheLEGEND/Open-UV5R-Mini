/* PC test of app/input.c (tests/input_host.py builds and runs it): the contacts an app can read and claim.
 *
 * What it asserts:
 *  - what is down is a bitmask, one bit per contact, PTT-A and PTT-B above the keypad's codes, and nothing the radio
 *    does not have (no power switch, no unused code);
 *  - every change is an edge: which contact, up or down, and the system's millisecond count, which only grows;
 *  - edges come oldest first, a read takes what it asks for and leaves the rest, and a reader slower than the ring
 *    loses the oldest, never the newest;
 *  - the feature is the open app's: nothing is claimed before one opens, a new app sees no edge from before it opened
 *    (not the key that opened it either), a background app's tick has nothing to claim or read, and a claim is
 *    exclusive;
 *  - a claim ends with INPUT_Reset for the app it is open for (app.c passes the app that goes), and a PTT held while
 *    the app goes is not the radio's again until it has been let go; another app's leave or eviction is not its own,
 *    and a background tick can neither claim nor release;
 *  - the power switch and EXIT cannot be claimed;
 *  - one claimed paddle is not both, and raw levels reach the app only while it owns both, PTT is armed and LOCK PTT is
 *    off. */
#include <stdio.h>
#include "app/input.h"

static int fails;
static uint32_t now;
static int s_app_a, s_app_b;           /* two apps, as app.c's AppDef_t's: the feature is the one it is open for */

static void ok(bool cond, const char *what)
{
	printf("%s %s\n", cond ? "ok  " : "FAIL", what);
	if (!cond)
		fails++;
}

/* a tick of the system, 10 ms after the one before */
static void tick(KEY_Code_t held, bool ptt_a, bool ptt_b)
{
	now += 10;
	uint32_t ptt = INPUT_PttMask(ptt_a, ptt_b);
	INPUT_Tick(now, held, ptt, ptt);
}

int main(void)
{
	InputEdge_t e[32];
	uint8_t n;

	ok((INPUT_ALL & INPUT_BIT(INPUT_POWER)) == 0, "the power switch is not a contact");
	ok((INPUT_ALL & 0x00E00000ul) == 0, "the codes above the keypad are not contacts");
	ok((INPUT_ALL & (INPUT_BIT(KEY_1) | INPUT_BIT(KEY_HASH) | INPUT_PTT)) ==
	   (INPUT_BIT(KEY_1) | INPUT_BIT(KEY_HASH) | INPUT_PTT), "the keypad and both PTTs are");

	/* nothing is an app's before one opens */
	tick(KEY_INVALID, true, false);
	ok(INPUT_Down() == INPUT_BIT(INPUT_PTT_A), "the contacts are read whether or not an app is open");
	ok(!INPUT_Claim(INPUT_BIT(INPUT_PTT_A)), "no app open: a claim is refused");
	ok(INPUT_Edges(e, 32) == 0, "no app open: no app's edges");
	tick(KEY_INVALID, false, false);

	/* an app opens */
	now = 0;
	INPUT_Open(&s_app_a);
	ok(INPUT_Down() == 0, "nothing down: an empty mask");
	ok(INPUT_Edges(e, 32) == 0, "and no edges");

	/* PTT-A: down, then up */
	tick(KEY_INVALID, true, false);
	ok(INPUT_Down() == INPUT_BIT(INPUT_PTT_A), "PTT-A down is its bit");
	n = INPUT_Edges(e, 32);
	ok(n == 1 && e[0].contact == INPUT_PTT_A && e[0].down && e[0].ms == now, "the press: one edge, with the time");
	tick(KEY_INVALID, false, false);
	ok(INPUT_Down() == 0, "PTT-A up: nothing down");
	n = INPUT_Edges(e, 32);
	ok(n == 1 && e[0].contact == INPUT_PTT_A && !e[0].down && e[0].ms == now, "the let-go: another edge, later");

	/* a key is its own contact */
	tick(KEY_1, false, false);
	ok(INPUT_Down() == INPUT_BIT(KEY_1), "a key down is its code's bit");
	n = INPUT_Edges(e, 32);
	ok(n == 1 && e[0].contact == KEY_1 && e[0].down && e[0].ms == now, "the key's press is an edge at its time");
	tick(KEY_INVALID, false, false);
	n = INPUT_Edges(e, 32);
	ok(n == 1 && e[0].contact == KEY_1 && !e[0].down, "and its let-go");

	/* two contacts, oldest first */
	tick(KEY_INVALID, true, false);
	n = INPUT_Edges(e, 32);
	ok(n == 1 && e[0].contact == INPUT_PTT_A && e[0].down && e[0].ms == now, "PTT-A down again, at its time");
	tick(KEY_INVALID, true, true);
	n = INPUT_Edges(e, 32);
	ok(n == 1 && e[0].contact == INPUT_PTT_B && e[0].down && e[0].ms == now, "a second contact's edge follows the first");
	tick(KEY_INVALID, false, false);
	n = INPUT_Edges(e, 32);
	ok(n == 2 && e[0].contact == INPUT_PTT_A && !e[0].down && e[1].contact == INPUT_PTT_B && !e[1].down,
	   "two let-gos, oldest first");
	ok(INPUT_Edges(e, 32) == 0, "and a second read has nothing left");

	/* claims */
	ok(INPUT_Claim(INPUT_BIT(INPUT_PTT_A)), "claim PTT-A");
	ok(INPUT_Taken(INPUT_BIT(INPUT_PTT_A)), "a claimed contact is not the radio's");
	ok(!INPUT_Taken(INPUT_BIT(INPUT_PTT_B)), "one nobody claimed is");
	ok(!INPUT_Claim(INPUT_BIT(INPUT_PTT_A)), "the same contact cannot be claimed again");
	ok(INPUT_Claim(INPUT_BIT(INPUT_PTT_B)), "another one can");
	ok(!INPUT_Claim(INPUT_BIT(INPUT_POWER)), "the power switch cannot be claimed");
	ok(!INPUT_Claim(INPUT_BIT(KEY_EXIT)), "EXIT cannot be claimed: an app always has a way out");
	ok(!INPUT_Claim(0), "claiming nothing is refused");
	INPUT_Release(INPUT_BIT(INPUT_PTT_B));
	ok(!INPUT_Taken(INPUT_BIT(INPUT_PTT_B)), "a released contact is the radio's again");
	ok(INPUT_Taken(INPUT_BIT(INPUT_PTT_A)), "and the other stays");

	/* a background app's tick: the feature is the open app's */
	INPUT_Foreground(false);
	ok(!INPUT_Claim(INPUT_BIT(KEY_1)), "a background app cannot claim a contact");
	n = INPUT_Edges(e, 32);
	ok(n == 0, "a background app reads no edges (and takes none from the open one)");
	INPUT_Foreground(true);

	/* a PTT held while the app goes: not the radio's until it is let go */
	tick(KEY_INVALID, true, true);
	INPUT_Reset(&s_app_a);
	ok(!INPUT_Claim(INPUT_BIT(KEY_2)), "after the app goes, nothing can be claimed");
	ok(INPUT_Taken(INPUT_BIT(INPUT_PTT_A)), "a PTT held through the app's leave is not the radio's");
	tick(KEY_INVALID, false, true);             /* A let go, B still down */
	ok(!INPUT_Taken(INPUT_BIT(INPUT_PTT_A)), "let go since: the radio may have it");
	ok(INPUT_Taken(INPUT_BIT(INPUT_PTT_B)), "still down: still not");
	tick(KEY_INVALID, false, false);
	ok(!INPUT_Taken(INPUT_BIT(INPUT_PTT_B)), "and when it goes up");

	const uint32_t ptt_b = INPUT_BIT(INPUT_PTT_B);
	INPUT_Open(&s_app_a);
	ok(INPUT_Claim(INPUT_PTT) && INPUT_Claimed(INPUT_PTT), "the keyer claims both contacts");
	INPUT_Tick(++now, KEY_INVALID, ptt_b, ptt_b);
	INPUT_Release(INPUT_PTT);
	INPUT_Reset(&s_app_a);
	/* After EXIT, the voice filter initially reports up even while the contact is still down. */
	INPUT_Tick(++now, KEY_INVALID, 0, ptt_b);
	ok(INPUT_Taken(ptt_b), "switching filters while held does not return PTT-B to voice TX");
	INPUT_Tick(++now, KEY_INVALID, ptt_b, ptt_b);
	ok(INPUT_Taken(ptt_b), "voice debounce completing during the same press leaves PTT-B muted");
	INPUT_Tick(++now, KEY_INVALID, 0, ptt_b);
	ok(INPUT_Taken(ptt_b), "holdoff lasts until both the physical contact and the voice filter are up");
	INPUT_Tick(++now, KEY_INVALID, 0, 0);
	ok(!INPUT_Taken(ptt_b), "a new press can reach voice TX after the handoff release");

	/* one contact is not both: the paddle path needs both claimed */
	INPUT_Open(&s_app_a);
	ok(INPUT_Claim(INPUT_BIT(INPUT_PTT_A)), "one paddle can be claimed");
	ok(!INPUT_Claimed(INPUT_PTT), "one paddle is not both");
	ok(INPUT_Claimed(INPUT_BIT(INPUT_PTT_A)), "the claimed one is reported");
	INPUT_Release(INPUT_PTT);
	INPUT_Reset(&s_app_a);

	/* raw levels only while the app owns both paddles, PTT is armed and LOCK PTT is off */
	const uint32_t ptt_a = INPUT_BIT(INPUT_PTT_A), ptt_other = INPUT_BIT(INPUT_PTT_B);
	ok(INPUT_PttShown(ptt_a, ptt_other, true, true, false) == ptt_a,
	   "both paddles, armed and unlocked: the raw level");
	ok(INPUT_PttShown(ptt_a, ptt_other, true, false, false) == 0, "before arming: no level");
	ok(INPUT_PttShown(ptt_a, ptt_other, true, true, true) == 0, "LOCK PTT: no level");
	ok(INPUT_PttShown(ptt_a, ptt_other, false, true, false) == ptt_other,
	   "without both paddles: the voice-debounced level");
	ok(INPUT_PttShown(ptt_a, ptt_other, false, true, true) == 0, "without both paddles and locked: no level");
	ok(INPUT_PttShown(ptt_a | INPUT_BIT(KEY_1), ptt_other | INPUT_BIT(KEY_2), true, true, false) == ptt_a,
	   "only the two PTT bits are levels");

	/* a new app sees no edge from before it opened: the key that opened it is not one of its own */
	tick(KEY_MENU, false, false);               /* the key that opens it */
	INPUT_Open(&s_app_a);
	ok(INPUT_Edges(e, 32) == 0, "the key that opened the app is not one of its edges");
	tick(KEY_MENU, false, false);               /* still held */
	ok(INPUT_Edges(e, 32) == 0, "a key held since before the app opened is not one of its edges either");
	ok((INPUT_Down() & INPUT_BIT(KEY_MENU)) != 0, "but it is down, and an app may see that");
	tick(KEY_INVALID, false, false);
	n = INPUT_Edges(e, 32);
	ok(n == 1 && e[0].contact == KEY_MENU && !e[0].down, "the let-go is: the first edge of its own");

	/* a reader slower than the ring loses the oldest, not the newest */
	for (int i = 0; i < 20; i++) {
		tick(KEY_INVALID, true, false);
		tick(KEY_INVALID, false, false);
	}
	n = INPUT_Edges(e, 32);
	ok(n == INPUT_EDGE_MAX, "the ring keeps the newest 16 edges");
	ok(n == INPUT_EDGE_MAX && !e[n - 1].down && e[n - 1].contact == INPUT_PTT_A, "the newest is the last let-go");

	/* a read in pieces */
	tick(KEY_INVALID, true, false);
	tick(KEY_INVALID, false, false);
	n = INPUT_Edges(e, 1);
	ok(n == 1 && e[0].contact == INPUT_PTT_A && e[0].down, "a read of one takes the oldest");
	n = INPUT_Edges(e, 1);
	ok(n == 1 && e[0].contact == INPUT_PTT_A && !e[0].down, "the next call takes the one after");

	/* every contact but EXIT can be claimed: the power switch is not among them */
	INPUT_Open(&s_app_a);
	ok(INPUT_Claim(INPUT_ALL & ~INPUT_BIT(KEY_EXIT)), "every contact but EXIT can be claimed");

	/* another app's leave or eviction is not the open app's: only its owner ends its claims (a new opening ends the
	 * claims above) */
	INPUT_Open(&s_app_a);
	ok(INPUT_Claim(INPUT_BIT(INPUT_PTT_A) | INPUT_BIT(KEY_1)), "A claims PTT-A and 1");
	INPUT_Reset(&s_app_b);                     /* app.c: B is evicted or leaves while A is in front */
	ok(INPUT_Taken(INPUT_BIT(INPUT_PTT_A)), "B's leaving leaves A's claims alone");
	ok(INPUT_Claim(INPUT_BIT(KEY_2)), "and A can still claim");
	ok(!INPUT_Claim(INPUT_BIT(KEY_1)), "what A has stays exclusive");
	INPUT_Foreground(false);                   /* a background app's tick */
	INPUT_Release(INPUT_BIT(KEY_1));
	ok(INPUT_Taken(INPUT_BIT(KEY_1)), "a background tick cannot release the open app's contact");
	INPUT_Foreground(true);
	INPUT_Release(INPUT_BIT(KEY_1));
	ok(!INPUT_Taken(INPUT_BIT(KEY_1)), "in front, A can");
	/* going to the background gives them back: a background app has no contacts */
	INPUT_Reset(&s_app_a);
	ok(!INPUT_Taken(INPUT_BIT(KEY_2)), "A going to the background gives its contacts back");
	ok(!INPUT_Claim(INPUT_BIT(KEY_3)), "and nothing is the background's to claim");
	ok(INPUT_Edges(e, 32) == 0, "nor to read");

	printf(fails ? "FAIL: %d\n" : "all ok\n", fails);
	return fails != 0;
}
