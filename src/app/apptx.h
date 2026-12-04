/* Open-UV5R-Mini: what a transmission leaves behind when the app that made it goes (app/apptx.c).
 *
 * The app API is held by discipline: RADIO_StartTx/EndTx and FMTX_* are the app's to call, and an app that
 * leaves halfway, or a leave() that stops early, used to leave the radio on the air. app.c calls these.
 *
 *   APPTX_End()    after an app's leave(): TX off, the FM transmitter closed, the PA off
 *   APPTX_Tick()   every tick: the ceiling, which holds even when the TX TIMEOUT setting is 0
 *   APPTX_Guard()  every tick: the PA off behind a transmission that is not there any more
 *
 * The ceiling is for the app's transmissions. The radio's own (voice PTT, a DTMF sequence, a repeater tail, a call
 * tone) follow the user's TX TIMEOUT in app.c and are not touched, however that setting is set.
 */
#ifndef APP_APPTX_H
#define APP_APPTX_H

#include <stdbool.h>
#include <stdint.h>

/* The longest an app's transmission lasts, whatever the TX TIMEOUT (TOT) setting says: 15 s x TOT while TOT is 1..3,
 * else this. One number. */
#define APPTX_CEILING_MS 60000u

/* The ceiling for a TOT setting (store/settings.h SET_TOT): 0 = the radio's own limit is off */
uint32_t APPTX_CeilingMs(uint8_t tot);

/* After an app's leave(): nothing it keyed goes on without it. Safe when nothing is transmitting. */
void APPTX_End(void);

/* Every tick, with the time it stood for and whether what is keyed is the app's (not the radio's own): true when it
 * ended a transmission at the ceiling. */
bool APPTX_Tick(uint32_t ms, bool app_tx, uint8_t tot);

/* Every tick: the PA back off when the radio is no longer transmitting (an app that keyed it and stopped halfway). */
void APPTX_Guard(void);

#endif
