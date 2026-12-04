/* Open-UV5R-Mini: guarded RF. See app/rf.h. */
#include "app/rf.h"
#include "app/apptx.h"
#include "app/io.h"
#include "app/program.h"
#include "app/remset.h"
#include "app/updater.h"
#include "module/loader.h"
#include "radio/radio.h"

#define REASON_NONE   0u
#define REASON_NO_APP 1u
#define REASON_NOT_RF 2u
#define REASON_HELD   3u
#define REASON_CORE   4u
#define REASON_IO     5u
#define REASON_POWER  6u
#define REASON_MODE   7u
#define REASON_TIME   8u
#define REASON_BAND   9u
#define REASON_TAKEN  10u
#define REASON_TIMEOUT 11u
#define REASON_TONE   12u
#define REASON_OVERLAY 13u

static const char *const WHY[] = {
	0, "NO APP", "NOT APP_RF", "RADIO HELD", "CORE HAS RADIO", "PIN OR WIRE HELD", "POWER UNDECIDED",
	"MODE UNDECIDED", "TIME UNDECIDED", "BAND REFUSED", "RADIO TAKEN", "TIMEOUT", "TONE UNDECIDED",
	"OVERLAY UNDECIDED",
};
#define WHY_COUNT (sizeof WHY / sizeof WHY[0])

#define RF_HANDLE 1u
#define S_OPEN    1u
#define S_FG      2u
#define S_PREP    4u
#define S_KEYED   8u
#define S_TONE    16u

/* In .ram2, not bss: the image has no free bss (phase 3b's state was 15 bytes and still overflowed it). */
static struct {
	const void *owner;
	uint32_t    freq, old, deadline;
	uint16_t    max_ms;
	uint8_t     flags, why;
} s_rf __attribute__((section(".ram2.rf")));

static void why_set(uint8_t r) { s_rf.why = r; }

/* The radio is the app's, and this is the one place that says so. */
static void rf_stop(void)             /* receive again; a timeout may key once more */
{
	if (s_rf.flags & S_KEYED)
		RADIO_EndTx();
	if (s_rf.flags & S_TONE)
		RADIO_BeepCancel();
	s_rf.flags &= (uint8_t)~(S_KEYED | S_TONE);
}

static void rf_close(void)            /* the app is done with it: the frequency goes back too */
{
	rf_stop();
	if ((s_rf.flags & S_PREP) && s_rf.old)
		gVfo.freq = s_rf.old;
	s_rf.flags &= (uint8_t)~S_PREP;
}

void RF_Open(const void *owner)
{
	rf_close();                       /* an app opened over another: nothing of it stays */
	s_rf.owner = owner;
	s_rf.flags = S_OPEN | S_FG;
	s_rf.freq = s_rf.old = s_rf.deadline = 0;
	s_rf.max_ms = 0;
	why_set(REASON_NONE);
}

void RF_Reset(const void *owner)
{
	if (!(s_rf.flags & S_OPEN) || owner != s_rf.owner)
		return;                       /* not the app it is open for */
	rf_close();
	if (s_rf.old)
		RADIO_Apply();                /* the frequency back, and listening again */
	s_rf.flags = 0;
	s_rf.owner = 0;
	why_set(REASON_NONE);
}

void RF_Foreground(bool fg)
{
	if (fg)
		s_rf.flags |= S_FG;
	else
		s_rf.flags &= (uint8_t)~S_FG;
}

void RF_LinkTaken(void)
{
	if (!(s_rf.flags & S_OPEN))
		return;
	rf_close();
	if (s_rf.old)
		RADIO_Apply();
	why_set(REASON_TAKEN);
}

void RF_Tick(void)
{
	if (!(s_rf.flags & S_KEYED))
		return;
	if (PROGRAM_Busy() || UPD_Busy() || REMSET_Busy()) {
		rf_close();
		why_set(REASON_CORE);
		return;
	}
	if ((int32_t)(gAppsUptimeMs - s_rf.deadline) >= 0) {   /* the app asked for at most this long */
		rf_stop();
		why_set(REASON_TIMEOUT);
	}
}

uint8_t RF_Request(uint32_t freq, uint8_t power, uint8_t mode, uint16_t max_ms)
{
	const char *band;

	if (!(s_rf.flags & S_OPEN) || !(s_rf.flags & S_FG)) {
		why_set(REASON_NO_APP);
		return false;
	}
	if (!MODULES_RfAllowed(s_rf.owner)) {
		why_set(REASON_NOT_RF);
		return false;
	}
	if ((s_rf.flags & (S_PREP | S_KEYED)) || RADIO_State() == RADIO_TX) {
		why_set(REASON_HELD);
		return false;
	}
	if (PROGRAM_Busy() || UPD_Busy() || REMSET_Busy()) {
		why_set(REASON_CORE);
		return false;
	}
	if (IO_Conflicting()) {
		why_set(REASON_IO);
		return false;
	}
	if (power != RF_POWER_CALIBRATED) {
		why_set(REASON_POWER);
		return false;                  /* no per-app calibration: the channel's own power only */
	}
	if (mode != RF_MODE_AS_IS) {
		why_set(REASON_MODE);
		return false;                  /* the overlay and other modes are the owner's call */
	}
	if (max_ms == 0u || max_ms > APPTX_CEILING_MS) {
		why_set(REASON_TIME);
		return false;                  /* no unbounded hold, and nothing past the app ceiling */
	}
	if ((band = RADIO_TxRefusalAt(freq)) != 0) {
		why_set(REASON_BAND);
		(void)band;                    /* the radio's own words are in RADIO_TxRefusal; the app gets a reason */
		return false;
	}
	s_rf.old = gVfo.freq;
	s_rf.freq = freq;
	s_rf.max_ms = max_ms;
	s_rf.deadline = 0;
	s_rf.flags |= S_PREP;              /* the handle: prepare and key know it is this app's */
	why_set(REASON_NONE);
	return RF_HANDLE;
}

bool RF_Prepare(uint8_t h)
{
	if (h != RF_HANDLE || !(s_rf.flags & S_PREP) || (s_rf.flags & S_KEYED)) {
		why_set(REASON_HELD);
		return false;
	}
	if (PROGRAM_Busy() || UPD_Busy() || REMSET_Busy()) {
		why_set(REASON_CORE);
		return false;
	}
	if (RADIO_TxRefusalAt(s_rf.freq) != 0) {
		why_set(REASON_BAND);
		return false;
	}
	gVfo.tx_freq = 0;                  /* the request's frequency is both ways (the radio's own tx_freq rule) */
	gVfo.freq = s_rf.freq;
	RADIO_Apply();                     /* PA off: this is the gap's retune */
	why_set(REASON_NONE);
	return true;
}

bool RF_Key(uint8_t h, bool on)
{
	if (h != RF_HANDLE || !(s_rf.flags & S_PREP)) {
		why_set(REASON_HELD);
		return false;
	}
	if (!on) {
		if (s_rf.flags & S_KEYED)
			RADIO_EndTx();
		s_rf.flags &= (uint8_t)~S_KEYED;
		why_set(REASON_NONE);
		return true;
	}
	if (s_rf.flags & S_KEYED)
		return true;
	if (PROGRAM_Busy() || UPD_Busy() || REMSET_Busy()) {
		why_set(REASON_CORE);
		return false;
	}
	if (IO_Conflicting() || RADIO_State() == RADIO_TX) {
		why_set(IO_Conflicting() ? REASON_IO : REASON_HELD);
		return false;
	}
	if (RADIO_TxRefusalAt(s_rf.freq) != 0 || !RADIO_StartTx()) {
		why_set(REASON_BAND);
		return false;
	}
	s_rf.flags |= S_KEYED;
	s_rf.deadline = (uint32_t)gAppsUptimeMs + s_rf.max_ms;
	why_set(REASON_NONE);
	return true;
}

void RF_Release(uint8_t h)
{
	if (h != RF_HANDLE || !(s_rf.flags & S_OPEN)) {
		why_set(REASON_HELD);
		return;
	}
	rf_close();
	if (s_rf.old)
		RADIO_Apply();
	s_rf.old = 0;
	why_set(REASON_NONE);
}

bool RF_Session(bool on)
{
	if (!(s_rf.flags & S_OPEN) || !(s_rf.flags & S_FG)) {
		why_set(REASON_NO_APP);
		return false;
	}
	if (!MODULES_RfAllowed(s_rf.owner)) {
		why_set(REASON_NOT_RF);
		return false;
	}
	if (on) {
		why_set(REASON_TIME);
		return false;                  /* the loop's timing under an app is not measured: refused */
	}
	why_set(REASON_NONE);
	return true;
}

bool RF_Overlay(uint8_t mode)
{
	if (!(s_rf.flags & S_OPEN) || !(s_rf.flags & S_FG)) {
		why_set(REASON_NO_APP);
		return false;
	}
	if (!MODULES_RfAllowed(s_rf.owner)) {
		why_set(REASON_NOT_RF);
		return false;
	}
	if (mode != 0u) {
		why_set(REASON_OVERLAY);
		return false;                  /* the overlay's sound and scan behaviour are undecided */
	}
	RADIO_Monitor(false);              /* off leaves no held squelch behind */
	why_set(REASON_NONE);
	return true;
}

bool RF_Sidetone(uint16_t hz, uint16_t ms)
{
	if (!(s_rf.flags & S_OPEN) || !(s_rf.flags & S_FG)) {
		why_set(REASON_NO_APP);
		return false;
	}
	if (!MODULES_RfAllowed(s_rf.owner)) {
		why_set(REASON_NOT_RF);
		return false;
	}
	if (hz < 200u || hz > 4000u || ms == 0u || ms > 1000u) {
		why_set(REASON_TONE);
		return false;                  /* outside the beep's tested range */
	}
	RADIO_Beep(hz, ms);
	s_rf.flags |= S_TONE;
	why_set(REASON_NONE);
	return true;
}

void RF_Cancel(void)
{
	RADIO_BeepCancel();
	s_rf.flags &= (uint8_t)~S_TONE;
}

const char *RF_Why(void)
{
	return s_rf.why < WHY_COUNT ? WHY[s_rf.why] : 0;
}
