/* Open-UV5R-Mini: AES TEXT (ENABLE_APP_TEXTAES): RESEARCH ONLY, off by default. TEXT with the packets encrypted by the AC695N's
 * own AES block (driver/aes.c, radio/txt.h), to try that block out. Not for the air: into a dummy load. It says so and waits
 * for a key before it does anything, sends with low power only, and refuses to work if the AES block gives a wrong answer to
 * a known block. Two radios with the same passphrase read each other.
 *
 * The passphrase and the keys are only in RAM while the app is open. docs/TEXT.md says what it does not protect against. */
#include "app/textcore.h"
#if APP_TEXTAES_ENABLE
#include "app/keys.h"
#include "driver/aes.h"
#include "driver/system.h"
#include "ui/status.h"
#include "ui/theme.h"

enum { A_WARN, A_PHRASE, A_OPEN, A_BROKEN };

static TextCore_t  T;
static TxaKeys_t   s_keys;
static char        s_phrase[TXA_PHRASE + 1u];
static uint8_t     s_at;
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

static const TcProto_t PAES = { "AES RESEARCH", &TC_MODEM_5RM, TXA_CHARS, true, seal, open };

static void aes_fed(const uint8_t key[16], const uint8_t in[16], uint8_t out[16])
{
	SYSTEM_WatchdogClear();
	AES_Encrypt(key, in, out);
}

static void start(void)
{
	TC_Line(8, "MAKING THE KEY...", COLOR_WARN);
	TXA_Keys(aes_fed, s_phrase, TXA_ROUNDS, &s_keys);
	__builtin_memset(s_phrase, 0, sizeof s_phrase);
	if (AES_Failed()) {
		s_at = A_BROKEN;
		return;
	}
	s_at = A_OPEN;
	T.proto = &PAES;
	TC_Enter(&T);
}

static void enter(void)
{
	s_at = AES_Test() ? A_WARN : A_BROKEN;
	s_redraw = true;
}

static void leave(void)
{
	if (s_at == A_OPEN)
		TC_Leave(&T);
	if (s_at == A_PHRASE)
		TEXT_End();
	__builtin_memset(&T, 0, sizeof T);
	__builtin_memset(&s_keys, 0, sizeof s_keys);
	__builtin_memset(s_phrase, 0, sizeof s_phrase);
}

static AppsResult_t key(KEY_Code_t k)
{
	if (s_at == A_OPEN)
		return TC_Key(&T, k);
	s_redraw = true;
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

static AppsResult_t tick(bool full)
{
	char b[TXA_PHRASE + 2u];

	if (s_at == A_OPEN && AES_Failed()) {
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
	if (s_at == A_BROKEN) {
		TC_Line(1, "THE CHIPS AES BLOCK", COLOR_TX);
		TC_Line(2, "GAVE A WRONG ANSWER.", COLOR_TX);
		TC_Line(3, "NOTHING IS SENT.", COLOR_TEXT);
		TC_Line(9, "EXIT BACK", COLOR_DIM);
	} else if (s_at == A_WARN) {
		TC_Line(0, "RESEARCH ONLY", COLOR_TX);
		TC_Line(2, "DO NOT USE WITHOUT", COLOR_WARN);
		TC_Line(3, "A DUMMY LOAD.", COLOR_WARN);
		TC_Line(5, "SENDS ENCRYPTED DATA", COLOR_TEXT);
		TC_Line(6, "WITH LOW POWER.", COLOR_TEXT);
		TC_Line(9, "* IT IS ON  EXIT BACK", COLOR_DIM);
	} else {
		TC_Line(0, "PASSPHRASE, 8 TO 16", COLOR_INFO);
		TEXT_Line(&T.te, b, TXA_PHRASE);
		TC_Line(2, b, COLOR_WARN);
		TC_Line(4, TEXT_ModeName(&T.te), COLOR_DIM);
		TC_Line(6, "THE SAME ON BOTH", COLOR_TEXT);
		TC_Line(9, "MENU OK  * DEL  F 123", COLOR_DIM);
	}
	return APPS_STAY;
}

const AppDef_t APP_TEXTAES = { "AES TEXT", enter, key, tick, leave, false, false,
	"RESEARCH ONLY:\nUSE A DUMMY LOAD\n\n1      WRITE\n2      READY MESSAGES\nUP/DN  PICK   MENU READ\n0      CLEAR THE LIST\nEXIT   STOP / LEAVE\n"
	"LOW POWER ALWAYS", 0 };
#endif
