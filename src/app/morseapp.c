/* Open-UV5R-Mini: MORSE (ENABLE_APP_MORSE): MENU -> APPS -> MORSE. Our own; the decoder and sender are
 * radio/morse.c.
 *
 * Reads Morse heard on the selected side and shows it as text, the speed it learned and the key level live. The key
 * is the carrier (CW keyed on and off: the signal against the squelch's levels) or the audio level (TONE: a keyed
 * tone on FM, as CW BEACON and most repeater IDs send; REG_64, not proven on a radio: the level shown tells). It
 * also sends: the typed text on the air (a 1000 Hz tone keyed on the carrier, through every transmit check, as CW
 * BEACON), or played on the speaker only, and groups of five random characters to practise copying, shown after
 * they play. Receive priority leaves it open (app.c hears()): it listens to the selected side itself.
 *
 * Keys: MENU edit the text, 1 send it on the air, 2 play it here, 3 a practice group, UP / DOWN send speed 5-40,
 * * source CARRIER / TONE, 4 / 6 the TONE level, 0 clear, any key stops sending, EXIT back.
 * Its state is in .ram2 (.bss is full). */
#include "app/apps.h"
#if APP_MORSE_ENABLE
#include "app/app.h"
#include "app/keys.h"
#include "driver/st7735s.h"
#include "radio/morse.h"
#include "radio/radio.h"
#include "ui/helper.h"
#include "ui/status.h"
#include "ui/textentry.h"
#include "ui/theme.h"

#define ROW_Y(r)  ((uint8_t)(13u + 10u * (r)))
#define LINES     6
#define COLS      21
#define TEXT_MAX  20
#define PRACTICE_HZ 700u

enum { IDLE = 0, ON_AIR, PLAYING };

static struct {
	MorseDec_t  dec;
	MorseSend_t snd;
	TextEntry_t te;
	char        line[LINES][COLS + 1];   /* heard, oldest first */
	uint8_t     col;
	char        text[TEXT_MAX + 1];      /* to send */
	char        group[6];                /* the practice group, shown once played */
	char        buf[COLS + 1];
	uint16_t    raw;                     /* the key's level now */
	uint8_t     wpm, mode;
	bool        typing, key, inited, show_group, redraw, full;
	const char *why;
	uint32_t    seed;
	uint16_t    ms;
} M __attribute__((section(".ram2.morseapp")));

static char *put(char *o, const char *s) { while (*s) *o++ = *s++; *o = 0; return o; }

static void scroll(void)
{
	for (int i = 0; i + 1 < LINES; i++)
		for (int k = 0; k <= COLS; k++)
			M.line[i][k] = M.line[i + 1][k];
	M.line[LINES - 1][0] = 0;
	M.col = 0;
}

static void heard(char c)
{
	if (c == ' ' && M.col == 0)
		return;
	if (M.col >= COLS)
		scroll();
	M.line[LINES - 1][M.col++] = c;
	M.line[LINES - 1][M.col] = 0;
	M.redraw = true;
}

static void clear(void)
{
	for (int i = 0; i < LINES; i++)
		M.line[i][0] = 0;
	M.col = 0;
}

/* the key: source, level (and the TONE threshold), KEY when down */
static void draw_key(void)
{
	bool tone = gMorseSource == MORSE_SRC_TONE;
	char *o = put(M.buf, tone ? "TONE " : "CARRIER ");
	o = APPS_PutInt(o, M.raw);
	if (tone) {
		o = put(o, "/");
		o = APPS_PutInt(o, gMorseToneLevel);
	}
	while (o < M.buf + COLS - 3)
		*o++ = ' ';
	put(o, M.key ? "KEY" : "   ");
	UI_PrintPadded(M.buf, 2, ROW_Y(6), M.key ? COLOR_RX : COLOR_DIM, COLOR_BG, COLS);
}

static void draw(void)
{
	char *o;

	if (M.full) {
		ST7735S_FillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, COLOR_BG);
		UI_TitleBar("MORSE", "");
	}
	M.full = false;
	UI_TitleRight(M.mode == ON_AIR ? "TX" : M.mode == PLAYING ? "PLAY" : "RX",
	              M.mode == ON_AIR ? COLOR_TX : M.mode == PLAYING ? COLOR_ACCENT : COLOR_RX);
	for (uint8_t r = 0; r < LINES; r++)
		UI_PrintPadded(M.line[r], 2, ROW_Y(r), COLOR_TEXT, COLOR_BG, COLS);

	draw_key();

	o = put(M.buf, "HEARD ");
	o = APPS_PutInt(o, MORSE_DecWpm(&M.dec));
	o = put(o, " SEND ");
	o = APPS_PutInt(o, M.wpm);
	put(o, " WPM");
	UI_PrintPadded(M.buf, 2, ROW_Y(7), COLOR_DIM, COLOR_BG, COLS);

	if (M.typing) {
		char t[COLS + 1];
		TEXT_Line(&M.te, t, COLS - 4);
		o = put(M.buf, t);
		while (o < M.buf + COLS - 3)
			*o++ = ' ';
		put(o, TEXT_ModeName(&M.te));
		UI_PrintPadded(M.buf, 2, 96, COLOR_WARN, COLOR_BG, COLS);
		UI_PrintPadded("", 2, 107, COLOR_DIM, COLOR_BG, COLS);
		UI_PrintPadded("MENU DONE * DEL F 123", 2, 118, COLOR_DIM, COLOR_BG, COLS);
		return;
	}
	if (M.show_group || M.mode == PLAYING) {
		o = put(M.buf, "GROUP ");
		put(o, M.show_group ? M.group : "?????");
	} else {
		o = put(M.buf, "> ");
		put(o, M.text);
	}
	UI_PrintPadded(M.buf, 2, 96, COLOR_ACCENT, COLOR_BG, COLS);
	UI_PrintPadded(M.why ? M.why : "", 2, 107, COLOR_WARN, COLOR_BG, COLS);
	UI_PrintPadded(M.mode ? "ANY KEY STOPS" : "1 TX 2 PLAY 3 PRACTICE", 2, 118, COLOR_DIM, COLOR_BG, COLS);
}

static void stop(void)
{
	if (M.mode == ON_AIR) {
		RADIO_TxToneOff();
		RADIO_EndTx();
	}
	if (M.mode == PLAYING && M.snd.text == M.group)
		M.show_group = true;
	M.mode = IDLE;
	M.redraw = true;
}

static void send(bool air, const char *what)
{
	M.why = 0;
	if (!what[0])
		return;
	if (air) {
		if (!RADIO_StartTx()) {
			M.why = RADIO_TxRefusal();
			if (!M.why)
				M.why = "TX REFUSED";
			return;
		}
		(void)RADIO_TxTone(17, true);    /* the generator on, then silent until an element */
		RADIO_TxToneSilence();
	}
	MORSE_SendStart(&M.snd, what, M.wpm, air ? 300u : 100u);
	M.mode = air ? ON_AIR : PLAYING;
	M.redraw = true;
}

static void practice(void)
{
	static const char SET[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
	M.seed ^= gAppsUptimeMs;
	for (int i = 0; i < 5; i++) {
		M.seed = M.seed * 1103515245u + 12345u;
		M.group[i] = SET[(M.seed >> 16) % (sizeof SET - 1u)];
	}
	M.group[5] = 0;
	M.show_group = false;
	send(false, M.group);
}

static void send_tick(void)
{
	if (M.mode == ON_AIR && RADIO_State() != RADIO_TX) {   /* the time-out timer (or anything else) ended it */
		M.mode = IDLE;
		M.why = "TX ENDED";
		M.redraw = true;
		return;
	}
	switch (MORSE_SendTick(&M.snd, APP_TICK_MS)) {
	case MORSE_ON:
		if (M.mode == ON_AIR)
			(void)RADIO_TxTone(17, true);
		else
			RADIO_Beep(PRACTICE_HZ, M.snd.left);
		break;
	case MORSE_OFF:
		if (M.mode == ON_AIR)
			RADIO_TxToneSilence();
		break;
	case MORSE_DONE:
		stop();
		break;
	default:
		break;
	}
}

static void enter(void)
{
	if (!M.inited) {                     /* .ram2 is not cleared at start-up */
		put(M.text, "CQ CQ DE N0CALL K");
		M.wpm = 15;
		M.seed = 1;
		M.inited = true;
	}
	if (M.wpm < 5 || M.wpm > 40)
		M.wpm = 15;
	clear();
	MORSE_DecReset(&M.dec);
	M.mode = IDLE;
	M.typing = M.show_group = M.key = false;
	M.why = 0;
	M.group[0] = 0;
	M.redraw = M.full = true;
}

static void leave(void)
{
	stop();
}

static AppsResult_t key(KEY_Code_t k)
{
	M.redraw = true;
	if (M.typing) {
		if (TEXT_Key(&M.te, k, gAppsUptimeMs) != TEXT_EDITING)
			M.typing = false;
		return APPS_STAY;
	}
	if (k == KEY_ACT_EXIT)
		return APPS_EXIT;
	if (M.mode) {                        /* any key stops it */
		stop();
		return APPS_STAY;
	}
	M.why = 0;
	switch (k) {
	case KEY_ACT_MENU:
		TEXT_Start(&M.te, M.text, TEXT_MAX, TEXT_FREE);
		M.typing = true;
		break;
	case KEY_1: send(true, M.text); break;
	case KEY_2: send(false, M.text); break;
	case KEY_3: practice(); break;
	case KEY_0: clear(); MORSE_DecReset(&M.dec); break;
	case KEY_STAR:
		gMorseSource = gMorseSource == MORSE_SRC_TONE ? MORSE_SRC_CARRIER : MORSE_SRC_TONE;
		MORSE_DecReset(&M.dec);
		break;
	case KEY_4:
		if (gMorseToneLevel > 4u)
			gMorseToneLevel = (uint16_t)(gMorseToneLevel - (gMorseToneLevel / 8u > 1u ? gMorseToneLevel / 8u : 1u));
		break;
	case KEY_6:
		if (gMorseToneLevel < 30000u)
			gMorseToneLevel = (uint16_t)(gMorseToneLevel + (gMorseToneLevel / 8u > 1u ? gMorseToneLevel / 8u : 1u));
		break;
	case KEY_ACT_UP:
		if (M.wpm < 40)
			M.wpm++;
		break;
	case KEY_ACT_DOWN:
		if (M.wpm > 5)
			M.wpm--;
		break;
	default:
		break;
	}
	return APPS_STAY;
}

static AppsResult_t tick(bool full)
{
	bool k;
	char c;

	if (full)
		M.redraw = M.full = true;
	if (M.mode)
		send_tick();
	k = RADIO_CwKey(gMorseSource == MORSE_SRC_TONE, gMorseToneLevel, &M.raw);
	c = MORSE_DecTick(&M.dec, k, APP_TICK_MS);
	if (c)
		heard(c);
	if ((M.ms = (uint16_t)(M.ms + APP_TICK_MS)) >= 250u) {   /* the level, four times a second */
		M.ms = 0;
		M.key = k;
		draw_key();
	}
	if (k != M.key) {                    /* only its own line: a whole screen would slow the sampling */
		M.key = k;
		draw_key();
	}
	if (M.redraw && (!M.key || M.full || M.typing || M.dec.held)) {   /* the rest between elements */
		M.redraw = false;
		draw();
	}
	return APPS_STAY;
}

const AppDef_t APP_MORSE = { "MORSE", enter, key, tick, leave, false, false,
	"MENU    EDIT TEXT\n1       SEND ON AIR\n2       PLAY HERE\n3       PRACTICE GROUP\nUP/DN   SEND SPEED\n"
	"*       CARRIER/TONE\n4 6     TONE LEVEL\n0       CLEAR\nEXIT    LEAVE" };
#endif
