/* Open-UV5R-Mini: guarded RF, the real-time session, the receive overlay and the sidetone for an APP_RF app.
 *
 * This is the app-facing half of phase 4: a table behind SYS_Feature(SYS_FEATURE_RF, RF_FEATURE_REV). It never hands
 * out a BK4819 register, a pin or a timing constant: every entry goes through the core's one owner (this file) and the
 * radio's own checks (RADIO_TxRefusalAt, RADIO_StartTx/EndTx).
 *
 * What ships refused, on purpose, because the goal leaves it to the owner:
 *  - any power but 0 ("the channel's calibrated power"), any mode but 0 ("as the radio is"), any max_ms of 0 or over
 *    APPTX_CEILING_MS, and the real-time session entry (the loop's timing under an app is not measured);
 *  - an app that did not declare APP_RF in its image (MODULES_RfAllowed, the one predicate every grant consults);
 *  - a band the radio refuses at that frequency, a core that has the radio (programming, an update, the picture), a
 *    second app while one holds it, a keyed radio, and an app that holds PC6, the wire or the fast clock;
 *  - a receive overlay other than "off" (the overlay's sound and its effect on scan/dual watch are undecided).
 * Every refusal sets why(); nothing is clamped.
 *
 * Ownership is singular: RF_Open/RF_Reset belong to the open app (leave, eviction, the power switch, a call, the sleep);
 * RF_LinkTaken is called where the link is taken (app.c's monitor branch and PROGRAM's own start, beside IO_LinkTaken).
 * Release, refusal, a timeout and an error all call RADIO_EndTx and put the app's frequency back, so the radio ends in
 * receive. RF_Tick enforces the app's own deadline and also ends a transmission when the core takes the radio.
 *
 * The session state lives in .ram2 (like s_rest_mark): the image has no free bss. */
#ifndef APP_RF_H
#define APP_RF_H

#include <stdbool.h>
#include <stdint.h>

#define RF_POWER_CALIBRATED 0u        /* the channel's calibrated power; anything else is refused */
#define RF_MODE_AS_IS       0u        /* the radio's current demodulation; anything else is refused */

typedef struct {
	uint16_t size;
	uint16_t rev;                     /* RF_FEATURE_REV */
	uint8_t  (*request)(uint32_t freq, uint8_t power, uint8_t mode, uint16_t max_ms);  /* 0: refused, see why() */
	bool     (*prepare)(uint8_t h);   /* PA off, tuned to the request's frequency, ready to key */
	bool     (*key)(uint8_t h, bool on);
	void     (*release)(uint8_t h);
	bool     (*session)(bool on);     /* true: the core keeps the loop awake (refused: not measured) */
	bool     (*overlay)(uint8_t mode);/* 0: off; others are refused until the owner decides */
	bool     (*sidetone)(uint16_t hz, uint16_t ms);
	void     (*cancel)(void);         /* the sidetone off now, no residue */
	const char *(*why)(void);         /* the last reason: "OK" after success, else the refusal */
} RfFeature_t;
#define RF_FEATURE_REV 1u

void RF_Init(void);                  /* once at start-up: .ram2 is not cleared */
void RF_Open(const void *owner);
void RF_Reset(const void *owner);
void RF_Foreground(bool fg);
void RF_LinkTaken(void);
void RF_Tick(void);                   /* every app tick: the deadline, and the core taking the radio */

uint8_t RF_Request(uint32_t freq, uint8_t power, uint8_t mode, uint16_t max_ms);
bool RF_Prepare(uint8_t h);
bool RF_Key(uint8_t h, bool on);
void RF_Release(uint8_t h);
bool RF_Session(bool on);
bool RF_Overlay(uint8_t mode);
bool RF_Sidetone(uint16_t hz, uint16_t ms);
void RF_Cancel(void);
const char *RF_Why(void);

#endif
