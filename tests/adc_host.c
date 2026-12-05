/* PC test of src/driver/adc.c's ADC_Sum (tests/adc_host.py builds and runs it).
 *
 * The wire's own fill accounting is tests/analog_host.c. This test owns the other half of the contract: the production
 * ADC_Sum must pause a running wire, poll its channel, and resume exactly what it paused (and pass the pause result
 * through). The ADC registers are host words; the wire functions are the test's.
 */
#include <stdio.h>
#include <stdbool.h>
#include "driver/adc.h"

static bool pause_ret = true;
static int pauses, resumes;
static bool resumed_with;

bool WIRE_Pause(void) { pauses++; return pause_ret; }
void WIRE_Resume(bool was) { resumes++; resumed_with = was; }

#include "../src/driver/adc.c"

static int fails;
static void ok(bool cond, const char *what)
{
	printf("%s %s\n", cond ? "ok  " : "FAIL", what);
	if (!cond)
		fails++;
}

int main(void)
{
	s_adc_res = 100;
	ok(ADC_Sum(ADC_CH_BATTERY, 3) == 300, "ADC_Sum sums the channel's three results");
	ok(pauses == 1 && resumes == 1 && resumed_with, "ADC_Sum pauses the wire and resumes what it paused");

	pause_ret = false;
	ok(ADC_Sum(ADC_CH_PA1, 1) == 100, "ADC_Sum still reads with no running wire");
	ok(pauses == 2 && resumes == 2 && !resumed_with, "a pause that did nothing is passed through as false");

	ok(ADC_Read(ADC_CH_BATTERY, 2) == 100, "ADC_Read averages through ADC_Sum");
	ok(ADC_Read(ADC_CH_BATTERY, 0) == 100, "ADC_Read with n = 0 uses one result, as its contract says");

	printf(fails ? "FAIL: %d\n" : "all ok\n", fails);
	return fails != 0;
}
