/* Open-UV5R-Mini: bare-metal entry (the fully open build). */
#include "app/app.h"
#include "app/rf.h"
#include "app/taskman.h"
#include "driver/system.h"

int main(void)
{
	uint32_t last, now, t0, busy = 0, from;

	TASKS_PaintStack();
	SYSTEM_TimeInit();
	APP_Init();
	last = SYSTEM_Ms();
	from = SYSTEM_Raw();
	for (;;) {
		t0 = SYSTEM_Raw();
		APP_Tick();
		busy += SYSTEM_Raw() - t0;
		if (SYSTEM_Raw() - from >= SYSTEM_TicksPerSec()) {   /* once a second: how busy that was */
			gCpuLoad = (uint8_t)(busy / ((SYSTEM_Raw() - from) / 100u + 1u));
			from = SYSTEM_Raw();
			busy = 0;
		}
		/* An APP_RF real-time session keeps the 2 ms loop, whatever the sleep state says. */
		SYSTEM_WaitUntil(last + (RF_SessionActive() || gSystemRest != 1u ? APP_TICK_MIN_MS : SYSTEM_REST_MS));
		now = SYSTEM_Ms();               /* the next tick is told how long this one really was */
		gAppTickMs = (uint16_t)(now - last > 250u ? 250u : now - last);
		last = now;
	}
}
