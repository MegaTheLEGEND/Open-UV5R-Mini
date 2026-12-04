/* The transmit time-out timer (stock setting 0x05, n x 15 s), split out of app.c so the host can drive the exact code
 * (tests/rf_cleanup_host.c). app.c keeps the two values and passes RADIO_State() == RADIO_TX and the stock setting
 * each tick. */
#ifndef APP_TOT_H
#define APP_TOT_H

#include <stdbool.h>
#include <stdint.h>

/* The timer's two values live in the caller (app.c), so taking the code out adds no static storage. */
/* True on the tick that reaches the limit; the timer has called RADIO_EndTx() then. */
bool TOT_Tick(uint32_t *tx_ms, uint8_t *left_s, bool tx, uint8_t tot, uint32_t tick_ms);

/* The app's transmit outcome, shared by app.c's UI and by the TOT response. Keeping it here lets the host execute the
 * response and inspect the same state the app publishes, rather than a copy of it. */
typedef struct {
	bool        tot_hit;       /* this transmission hit TX TIMEOUT */
	bool        tx_refused;    /* the bottom line reports a refusal */
	const char *tx_why;        /* the refusal text, when tx_refused */
} TOT_TxState_t;

extern TOT_TxState_t gTotTx;

/* What APP_TxRefused reads: the published refusal text, or NULL. */
const char *TOT_Refusal(void);

/* What app.c's bottom line calls: copy the published refusal text into out (bounded) and report whether it did. This
 * is the app's actual display read, so the host can render and assert it instead of reading gTotTx separately. */
bool TOT_RefusalText(char *out, uint8_t max);

/* The app's bottom-line publication: the reader plus the COLOR_TX decision. app.c's main_view calls this, and the
 * host asserts both fields the real screen gets. */
bool TOT_BottomLine(char *out, uint8_t max, uint16_t *color);

/* One app TOT tick: run the timer and, at its limit, the response. app.c calls this in APP_Tick, so the host runs
 * the same app-level TOT path rather than only the timer or only the response. */
bool TOT_AppTick(uint32_t *tx_ms, uint8_t *left_s, bool tx, uint8_t tot, uint32_t tick_ms);

/* The app's response to a timeout: set its outcome, publish the reason, beep, close the keyed RF session through
 * RF_Tick (the app stays the RF owner) and release the app's PTT claim now, rather than waiting for the leave. */
void TOT_Response(void);

#endif
