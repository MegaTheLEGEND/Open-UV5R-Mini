/* Open-UV5R-Mini: AES TEXT (ENABLE_APP_TEXTAES): RESEARCH ONLY, off by default. Messages in a group, the packets encrypted by the
 * AC695N's own AES block (driver/aes.c, radio/txt.h), to try that block and the modem out. Not for the air: into a dummy load.
 * It says so and waits for a key before it does anything, starts with low power, and refuses to work if the AES block gives a
 * wrong answer to a known block.
 *
 * All radios with the same passphrase, in the same room (each has keys of its own), on the same frequency and speed are a
 * group: everyone reads what one sends and answers with a name; 4 asks the others for messages that were missed. Speed,
 * power, the carrier before a packet, the room and the name are set with 3.
 *
 * The passphrase and the keys are only in RAM while the app is open. docs/TEXT.md says what it does not protect against. */
#define TC_ROOMS 1
#include "app/textcore.h"
#if APP_TEXTAES_ENABLE
#include "app/textcore.c"                /* this app's own copy, with the group parts */
#include "driver/aes.h"

enum { A_WARN, A_PHRASE, A_BROKEN, A_OPEN, A_SET, A_NAME };

/* slow to fast. REG_72 is baud * 10.32444; bits 3-1 of REG_58 the receive filter (0 for 1200 baud, 3 for 2400) */
static const struct { uint16_t baud, r72, r58; } SPEED[] = {
	{ 150, 1549, 0x0301 }, { 300, 3097, 0x0301 }, { 450, 4646, 0x0301 }, { 1200, 12389, 0x0301 }, { 2400, 24779, 0x0307 }, { 4800, 49557, 0x0307 },
};
#define SPEEDS  (sizeof SPEED / sizeof SPEED[0])
#define SPEED_0 2u
enum { S_SPEED, S_POWER, S_LEAD, S_ROOM, S_NAME, SETS };
static const uint16_t LEAD[] = { 500, 1000, 2000, 0 };

static TextCore_t  T;
static TxaKeys_t   s_keys;
static uint8_t     s_master[16];
static char        s_phrase[TXA_PHRASE + 1u];
static uint8_t     s_at, s_row, s_speed, s_lead, s_room;
static bool        s_redraw;

static void seal(const TxtPkt_t *k, uint8_t *p)
{
	uint8_t nonce[5];

	for (unsigned i = 0; i < sizeof nonce; i++) {
		nonce[i] = (uint8_t)(TC_Random() >> 8);
		SYSTEM_DelayUs(37);
	}
	TXA_Seal(AES_Encrypt, &s_keys, nonce, k, p);
	if (AES_Failed())                    /* never the text itself */
		__builtin_memset(p, 0x55, TXT_LEN);
}

static bool open(const uint8_t *p, TxtPkt_t *k) { return TXA_Open(AES_Encrypt, &s_keys, p, k); }

static void aes_fed(const uint8_t key[16], const uint8_t in[16], uint8_t out[16])
{
	SYSTEM_WatchdogClear();
	AES_Encrypt(key, in, out);
}

/* the settings into the modem, and the keys of the room */
static void apply(void)
{
	s_modem = TC_MODEM_5RM;
	s_modem.r72 = SPEED[s_speed].r72;
	s_modem.r58 = SPEED[s_speed].r58;
	T.air_ms = (uint16_t)(70u + 416000u / SPEED[s_speed].baud);      /* 52 bytes */
	T.lead_ms = LEAD[s_lead];
	APPS_PutInt(put(s_title, "AES ROOM "), s_room);
	TXA_Room(AES_Encrypt, s_master, s_room, &s_keys);
}

static void start(void)
{
	TC_Line(8, "MAKING THE KEY...", COLOR_WARN);
	TXA_Master(aes_fed, s_phrase, TXA_ROUNDS, s_master);
	__builtin_memset(s_phrase, 0, sizeof s_phrase);
	if (AES_Failed()) {
		s_at = A_BROKEN;
		return;
	}
	s_at = A_OPEN;
	s_speed = SPEED_0;
	apply();
	TC_Enter(&T);
	APPS_PutInt(put(T.name, "R"), T.me);
}

static void enter(void)
{
	s_at = AES_Test() ? A_WARN : A_BROKEN;
	s_redraw = true;
}

static void leave(void)
{
	if (s_at >= A_OPEN)
		TC_Leave(&T);
	if (s_at == A_PHRASE || s_at == A_NAME)
		TEXT_End();
	__builtin_memset(&T, 0, sizeof T);
	__builtin_memset(&s_keys, 0, sizeof s_keys);
	__builtin_memset(s_master, 0, sizeof s_master);
	__builtin_memset(s_phrase, 0, sizeof s_phrase);
}

static void set_next(void)
{
	if (s_row == S_SPEED)
		s_speed = (uint8_t)((s_speed + 1u) % SPEEDS);
	else if (s_row == S_POWER)
		T.high = !T.high;
	else if (s_row == S_LEAD)
		s_lead = (s_lead + 1u) & 3u;
	else if (s_row == S_ROOM) {
		s_room = (uint8_t)((s_room + 1u) % TXA_ROOMS);
		T.n = T.sel = T.heard = T.wants = 0;    /* the messages were the other room's */
	} else {
		s_at = A_NAME;
		TEXT_Start(&T.te, T.name, TC_NAME, TEXT_FREE);
	}
	apply();
	T.redraw = true;
}

static AppsResult_t key(KEY_Code_t k)
{
	s_redraw = true;
	if (s_at == A_OPEN) {
		if (k != KEY_3 || T.view != V_LIST)
			return TC_Key(&T, k);
		if (!TC_Idle(&T))                /* not while one is on its way: the speed and the key stay */
			TC_Say(&T, "STILL SENDING");
		else
			s_at = A_SET;
		return APPS_STAY;
	}
	if (s_at == A_SET) {
		if (k == KEY_ACT_EXIT) {
			s_at = A_OPEN;
			T.redraw = T.full = true;
			rx_arm(&T);
		} else if (k == KEY_ACT_UP || k == KEY_ACT_DOWN)
			s_row = (uint8_t)((s_row + (k == KEY_ACT_UP ? SETS - 1u : 1u)) % SETS);
		else if (k == KEY_ACT_MENU)
			set_next();
		return APPS_STAY;
	}
	if (s_at == A_NAME) {
		if (TEXT_Key(&T.te, k, gAppsUptimeMs) != TEXT_EDITING)
			s_at = A_SET;
		return APPS_STAY;
	}
	if (s_at == A_PHRASE) {
		TextResult_t r = TEXT_Key(&T.te, k, gAppsUptimeMs);
		if (r == TEXT_CANCEL)
			return APPS_EXIT;
		if (r == TEXT_DONE) {
			if (s_phrase[0] && s_phrase[7])  /* 8 and more */
				start();
			else
				TEXT_Start(&T.te, s_phrase, TXA_PHRASE, TEXT_FREE);
		}
		return APPS_STAY;
	}
	if (k == KEY_ACT_EXIT)
		return APPS_EXIT;
	if (k == KEY_STAR && s_at == A_WARN) {
		s_at = A_PHRASE;
		TEXT_Start(&T.te, s_phrase, TXA_PHRASE, TEXT_FREE);
	}
	return APPS_STAY;
}

static void set_row(uint8_t r, const char *name, const char *value)
{
	char b[24];

	put(put(put(b, r == s_row ? "> " : "  "), name), value);
	TC_Line((uint8_t)(1u + r), b, r == s_row ? COLOR_ACCENT : COLOR_TEXT);
}

static void draw_set(void)
{
	char b[TC_NAME + 8u];

	put(APPS_PutInt(b, SPEED[s_speed].baud), " BAUD");
	set_row(S_SPEED, "SPEED ", b);
	set_row(S_POWER, "POWER ", T.high ? "HIGH" : "LOW");
	put(APPS_PutInt(b, T.lead_ms), " MS");
	set_row(S_LEAD, "CARRIER ", b);
	APPS_PutInt(b, s_room);
	set_row(S_ROOM, "ROOM ", b);
	if (s_at == A_NAME)
		TEXT_Line(&T.te, b, TC_NAME);
	set_row(S_NAME, "NAME ", s_at == A_NAME ? b : T.name);
	if (T.high)
		TC_Line(7, "DUMMY LOAD ONLY", COLOR_TX);
	TC_Line(9, "MENU CHANGE", COLOR_DIM);
}

static AppsResult_t tick(bool full)
{
	char b[TXA_PHRASE + 2u];

	if (s_at >= A_OPEN && AES_Failed()) {
		TC_Leave(&T);
		s_at = A_BROKEN;
		s_redraw = true;
	}
	if (s_at == A_OPEN) {
		TC_Tick(&T);
		TC_Draw(&T, full);
		return APPS_STAY;
	}
	if (!full && !s_redraw)
		return APPS_STAY;
	s_redraw = false;
	ST7735S_FillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, COLOR_BG);
	UI_TitleBar("AES RESEARCH", "");
	if (s_at >= A_SET)
		draw_set();
	else if (s_at == A_BROKEN) {
		TC_Line(1, "THE CHIPS AES BLOCK", COLOR_TX);
		TC_Line(2, "IS WRONG. NOT SENDING", COLOR_TX);
	} else if (s_at == A_WARN) {
		TC_Line(0, "RESEARCH ONLY", COLOR_TX);
		TC_Line(2, "DUMMY LOAD ONLY", COLOR_WARN);
		TC_Line(9, "* IT IS ON", COLOR_DIM);
	} else {
		TC_Line(0, "PASSPHRASE, 8 TO 16", COLOR_INFO);
		TEXT_Line(&T.te, b, TXA_PHRASE);
		TC_Line(2, b, COLOR_WARN);
		TC_Line(4, TEXT_ModeName(&T.te), COLOR_DIM);
		TC_Line(9, "MENU OK  * DEL  F 123", COLOR_DIM);
	}
	return APPS_STAY;
}

const AppDef_t APP_TEXTAES = { "AES TEXT", enter, key, tick, leave, false, false,
	"DUMMY LOAD ONLY\n4  GET MISSED ONES\n0  CLEAR", 0 };
#endif
