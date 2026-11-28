/* Open-UV5R-Mini: CW beacon (ENABLE_APP_CWBEACON), after the Beacon app of F4HWN's UV-K5 firmware (Morse ID, timed
 * TX, a safe READY screen): sends a line of Morse on the selected side, once or every few minutes.
 *
 * Keyed in the app's tick (not blocking): the transmitter stays on for the whole message and the BK4819's tone
 * generator (RADIO_TxTone code 17, 1000 Hz, mic out, heard locally) is switched on and off for the elements. Every
 * transmit check applies (TX LOCK, busy and battery locks are the main screen's, so only RADIO_StartTx's here), and
 * the time-out timer still ends a long one. The text is kept in RAM only (lost at power-off).
 *
 * Keys: MENU edit the text (keypad letters, F numbers), 1 send now, 2 repeat on/off, * / # repeat interval 1-30 min,
 * UP / DOWN speed 5-30 words a minute, EXIT stops and goes back. */
#include "app/apps.h"
#if APP_CWBEACON_ENABLE
#include "app/app.h"
#include "app/keys.h"
#include "radio/radio.h"
#include "ui/screen_apps.h"
#include "ui/textentry.h"

#define TEXT_MAX 20

static struct {
	UiInfo_t     p;
	char         text[TEXT_MAX + 1];
	char         wpm_s[8], rep_s[12], st_s[22];
	TextEntry_t  te;
	bool         typing, sending, repeat, inited;
	uint8_t      wpm, every_min;
	uint8_t      ch, el;                  /* the character being sent, its element */
	bool         on;                      /* tone on now */
	uint16_t     el_ms;                   /* time left in this element or gap */
	uint32_t     next_ms;                 /* repeat: when the next one starts (gAppsUptimeMs) */
	const char  *why;                     /* the last refusal */
} C __attribute__((section(".ram2.cwbeacon")));

/* letters and digits as dots (0) and dashes (1), most significant first, under a leading 1 */
static uint8_t code(char c)
{
	static const uint8_t L[26] = { 0x06, 0x11, 0x15, 0x09, 0x02, 0x14, 0x0B, 0x10, 0x04, 0x1E, 0x0D, 0x12, 0x07,
		0x05, 0x0F, 0x16, 0x1B, 0x0A, 0x08, 0x03, 0x0C, 0x18, 0x0E, 0x19, 0x1D, 0x13 };
	static const uint8_t D[10] = { 0x3F, 0x2F, 0x27, 0x23, 0x21, 0x20, 0x30, 0x38, 0x3C, 0x3E };
	if (c >= 'a' && c <= 'z')
		c = (char)(c - 32);
	if (c >= 'A' && c <= 'Z')
		return L[c - 'A'];
	if (c >= '0' && c <= '9')
		return D[c - '0'];
	if (c == '/')
		return 0x32;                     /* -..-. */
	if (c == '?')
		return 0x4C;                     /* ..--.. */
	return 0;                            /* space and anything else: a word gap */
}
static uint8_t code_len(uint8_t c) { uint8_t n = 0; while (c > 1u) { c >>= 1; n++; } return n; }
static uint16_t dot(void) { return (uint16_t)(1200u / C.wpm); }

static char *put(char *o, const char *s) { while (*s) *o++ = *s++; *o = 0; return o; }

static void show(void)
{
	char *o = APPS_PutInt(C.wpm_s, C.wpm);
	put(o, " WPM");
	if (C.repeat) {
		o = put(C.rep_s, "EVERY ");
		o = APPS_PutInt(o, C.every_min);
		put(o, " MIN");
	} else
		put(C.rep_s, "OFF");
	if (C.sending) {
		o = put(C.st_s, "ON AIR ");
		APPS_PutInt(o, C.ch);
	} else if (C.why)
		put(C.st_s, C.why);
	else if (C.repeat) {
		uint32_t left = C.next_ms > gAppsUptimeMs ? (C.next_ms - gAppsUptimeMs) / 1000u : 0;
		o = put(C.st_s, "NEXT IN ");
		o = APPS_PutInt(o, (int)left);
		put(o, " S");
	} else
		put(C.st_s, "READY");
	C.p.title = "CW BEACON";
	C.p.label[0] = "TEXT";   C.p.value[0] = C.text;
	C.p.label[1] = "SPEED";  C.p.value[1] = C.wpm_s;
	C.p.label[2] = "REPEAT"; C.p.value[2] = C.rep_s;
	C.p.label[3] = "STATE";  C.p.value[3] = C.st_s;
	C.p.label[4] = 0;
	C.p.hint = C.typing ? "MENU DONE * DEL F 123" : "1 SEND 2 RPT MENU TEXT";
}

static void stop(void)
{
	if (!C.sending)
		return;
	C.sending = false;
	C.on = false;
	RADIO_TxToneOff();
	RADIO_EndTx();
}

static void begin(void)
{
	if (C.sending || !C.text[0])
		return;
	C.why = 0;
	if (!RADIO_StartTx()) {
		C.why = RADIO_TxRefusal();
		if (!C.why)
			C.why = "TX REFUSED";
		C.repeat = false;
		return;
	}
	C.sending = true;
	C.ch = C.el = 0;
	C.on = false;
	C.el_ms = 300;                       /* a moment of carrier before the first element */
	(void)RADIO_TxTone(17, true);        /* the generator on, then silent until an element */
	RADIO_TxToneSilence();
}

/* one step of the keying: called every tick while sending */
static void key_tick(void)
{
	if (RADIO_State() != RADIO_TX) {     /* the time-out timer (or anything else) ended it */
		C.sending = false;
		C.on = false;
		C.why = "TX ENDED";
		return;
	}
	if (C.el_ms > APP_TICK_MS) {
		C.el_ms = (uint16_t)(C.el_ms - APP_TICK_MS);
		return;
	}
	if (C.on) {                          /* an element ends: one dot of gap, three after a character */
		uint8_t c = code(C.text[C.ch]);
		C.on = false;
		RADIO_TxToneSilence();
		if (++C.el >= code_len(c)) {
			C.el = 0;
			C.ch++;
			C.el_ms = (uint16_t)(3u * dot());
		} else
			C.el_ms = dot();
		return;
	}
	if (!C.text[C.ch]) {                 /* the end */
		stop();
		if (C.repeat)
			C.next_ms = gAppsUptimeMs + (uint32_t)C.every_min * 60000u;
		return;
	}
	uint8_t c = code(C.text[C.ch]);
	if (!c) {                            /* a space: seven dots in all, three already */
		C.ch++;
		C.el_ms = (uint16_t)(4u * dot());
		return;
	}
	uint8_t n = code_len(c);
	bool dash = (c >> (n - 1u - C.el)) & 1u;
	C.on = true;
	(void)RADIO_TxTone(17, true);
	C.el_ms = (uint16_t)((dash ? 3u : 1u) * dot());
}

static void enter(void)
{
	if (!C.inited) {                     /* .ram2 is not cleared at start-up */
		put(C.text, "VVV DE N0CALL");
		C.wpm = 15;
		C.every_min = 10;
		C.inited = true;
	}
	if (C.wpm < 5 || C.wpm > 30)
		C.wpm = 15;
	C.typing = C.sending = C.repeat = false;
	C.why = 0;
	show();
	UI_InfoDraw(&C.p, true);
}

static void leave(void)
{
	stop();
	C.repeat = false;
}

static AppsResult_t key(KEY_Code_t k)
{
	if (C.typing) {
		TextResult_t r = TEXT_Key(&C.te, k, gAppsUptimeMs);
		if (r != TEXT_EDITING)
			C.typing = false;
		show();
		UI_InfoDraw(&C.p, true);
		return APPS_STAY;
	}
	if (k == KEY_ACT_EXIT)
		return APPS_EXIT;
	if (C.sending) {                     /* any key stops it */
		stop();
		C.repeat = false;
	} else if (k == KEY_ACT_MENU) {
		TEXT_Start(&C.te, C.text, TEXT_MAX, TEXT_FREE);
		C.typing = true;
	} else if (k == KEY_1)
		begin();
	else if (k == KEY_2) {
		C.repeat = !C.repeat;
		if (C.repeat)
			begin();
	} else if (k == KEY_STAR && C.every_min > 1)
		C.every_min--;
	else if (k == KEY_HASH && C.every_min < 30)
		C.every_min++;
	else if (k == KEY_ACT_UP && C.wpm < 30)
		C.wpm++;
	else if (k == KEY_ACT_DOWN && C.wpm > 5)
		C.wpm--;
	show();
	UI_InfoDraw(&C.p, true);
	return APPS_STAY;
}

static AppsResult_t tick(bool full)
{
	static uint16_t ms;
	bool was = C.sending;

	if (C.sending)
		key_tick();
	else if (C.repeat && gAppsUptimeMs >= C.next_ms)
		begin();
	if (C.typing) {
		if (full)
			UI_InfoDraw(&C.p, true);
		return APPS_STAY;
	}
	if (was != C.sending || (ms = (uint16_t)(ms + APP_TICK_MS)) >= 1000u || full) {
		ms = 0;
		show();
		UI_InfoDraw(&C.p, full || was != C.sending);
	}
	return APPS_STAY;
}

const AppDef_t APP_CWBEACON = { "CW BEACON", enter, key, tick, leave, false, false,
	"MENU    EDIT TEXT\n1       SEND NOW\n2       REPEAT ON/OFF\n* #     INTERVAL\nUP/DN   SPEED (WPM)\nANY KEY STOPS TX\nEXIT    LEAVE" };
#endif
