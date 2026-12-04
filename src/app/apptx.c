/* Open-UV5R-Mini: what a transmission leaves behind. See app/apptx.h. */
#include "app/apptx.h"
#include "driver/bk4819.h"
#include "platform/jl_sdk/fmtx.h"
#include "radio/radio.h"

#ifndef APP_FMTX_ENABLE
#define APP_FMTX_ENABLE 0
#endif

/* The time this transmission has been keyed, and only while it is the app's: an FM broadcast is not keyed (FMTX_Key
 * is the Morse key) and the radio's own voice PTT, tail and DTMF are the TX TIMEOUT's (app/tot.c TOT_AppTick). */
static uint32_t s_keyed_ms;
static bool     s_keyed_was, s_keyed_fmtx;

uint32_t APPTX_CeilingMs(uint8_t tot)
{
	return tot && tot < 4u ? 15000u * tot : APPTX_CEILING_MS;
}

/* what is keyed: the radio, or the FM transmitter's Morse key. *fmtx says which. */
static bool keyed(bool *fmtx)
{
	if (RADIO_State() == RADIO_TX) {
		*fmtx = false;
		return true;
	}
	*fmtx = true;
#if APP_FMTX_ENABLE
	return FMTX_IsKeyed();
#else
	return false;
#endif
}

void APPTX_End(void)
{
	RADIO_EndTx();                       /* the PA off, the receiver back (radio/radio.c) */
#if APP_FMTX_ENABLE
	if (FMTX_IsOpen())
		FMTX_Close();
#endif
	s_keyed_ms = 0;
	s_keyed_was = false;
}

bool APPTX_Tick(uint32_t ms, bool app_tx, uint8_t tot)
{
	bool fmtx, k = keyed(&fmtx);

	if (!k || !app_tx) {                 /* nothing keyed, or the radio's own transmission (TX TIMEOUT's) */
		s_keyed_ms = 0;
		s_keyed_was = false;
		return false;
	}
	if (!s_keyed_was || fmtx != s_keyed_fmtx) {   /* another transmission: its own ceiling */
		s_keyed_ms = 0;
		s_keyed_fmtx = fmtx;
	}
	s_keyed_was = true;
	s_keyed_ms += ms;
	if (s_keyed_ms < APPTX_CeilingMs(tot))
		return false;
	APPTX_End();
	return true;
}

void APPTX_Guard(void)
{
	static bool was;
	bool tx = RADIO_State() == RADIO_TX;

	if (was && !tx)                      /* it keyed the PA and the transmission ended without RADIO_EndTx */
		BK4819_SetPa(0, 0);
	was = tx;
}
