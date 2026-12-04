/* PC test of a system built without the input feature (tests/featureoff_host.py: module/feature.c with INPUT_ENABLE=0).
 *
 * What it asserts: SYS_Feature is still in such a system, and answers NULL for the input feature at every revision, so
 * an app that asks for it gets nothing and falls back to key() — the plan's phase 2 exit (section 14). */
#include <stdio.h>
#include "module/feature.h"
#include "app/input.h"
#include "app/serial.h"

static int fails;

/* the firmware's: app/updater.c and app/program.c, and the cable (app/serial.c is linked in here too) */
bool UPD_Busy(void) { return false; }
bool PROGRAM_Busy(void) { return false; }
bool PROGRAM_Ready(void) { return true; }
bool REMSET_Busy(void) { return false; }
void UART_Send(const uint8_t *data, uint32_t len) { (void)data; (void)len; }


static void ok(bool cond, const char *what)
{
	printf("%s %s\n", cond ? "ok  " : "FAIL", what);
	if (!cond)
		fails++;
}

int main(void)
{
	ok(INPUT_ENABLE == 0, "built with the input feature switched out");
	ok(SYS_Feature(SYS_FEATURE_INPUT, 0) == 0, "the input feature: NULL, at any revision");
	ok(SYS_Feature(SYS_FEATURE_INPUT, INPUT_FEATURE_REV) == 0, "and at its own revision: NULL");
	ok(SYS_Feature(SYS_FEATURE_INPUT, INPUT_FEATURE_REV + 1) == 0, "a newer revision: NULL");
	ok(SYS_Feature(0, 0) == 0 && SYS_Feature(99, 0) == 0, "no other id resolves either");
	ok(SYS_Feature(SYS_FEATURE_SERIAL, SERIAL_FEATURE_REV) != 0, "the cable's session is in every build (it is not the input feature)");

	printf(fails ? "FAIL: %d\n" : "all ok\n", fails);
	return fails ? 1 : 0;
}
