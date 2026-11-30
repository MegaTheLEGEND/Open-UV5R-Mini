/* Open-UV5R-Mini: the text messages of TEXT (app/textcore.c): the BK4819's FSK modem, sending until it is answered, the
 * messages and the screens. */
#ifndef APP_TEXTCORE_H
#define APP_TEXTCORE_H

#include "app/apps.h"
#include "radio/txt.h"
#include "ui/textentry.h"

/* how the chip is set for a kind of packet */
typedef struct {
	uint16_t r72, r58, r5a, r5b, r5c, r5d_tx, r5d_rx;
	uint16_t r59_tx, r59_rx;             /* REG_59 without the FIFO and on bits */
	uint16_t tx_on, rx_on;               /* REG_59's on bits: 11 transmit, 12 receive, 13 scramble */
	uint8_t  words;                      /* in a packet */
	uint8_t  full;                       /* words at each "almost full" */
	bool     flat;                       /* sent with the audio filters off and a set deviation (the 5RM packets) */
	int16_t  offset;                     /* the receiver that far off at first, Hz */
} TcModem_t;

/* a kind of message */
typedef struct {
	const char      *name;               /* in the title */
	const TcModem_t *modem;
	uint8_t          chars;              /* in a part; 0: the whole message in one packet, not answered (UV-K5) */
	bool             low;                /* sent with low power, whatever the side is set to */
	void           (*seal)(const TxtPkt_t *k, uint8_t *p);
	bool           (*open)(const uint8_t *p, TxtPkt_t *k);
} TcProto_t;

extern const TcModem_t TC_MODEM_5RM;

#define TC_MSGS 7u

enum { TC_IN, TC_SENDING, TC_SENT, TC_DELIVERED, TC_FAILED };

typedef struct { uint8_t state, id; bool fresh; char text[TXT_MAX + 1u]; } TcMsg_t;

typedef struct {
	const TcProto_t *proto;
	/* the messages, newest first */
	TcMsg_t     msg[TC_MSGS];
	uint8_t     n, sel, top;
	/* the screen */
	uint8_t     view, quick;
	bool        redraw, full;
	const char *say;
	uint16_t    say_ms;
	TextEntry_t te;
	char        edit[TXT_MAX + 1u];
	/* the modem */
	uint16_t    rx[36];
	uint8_t     rx_n;
	bool        rx_on;
	uint16_t    rx_ms;
	int16_t     offset, learned;         /* Hz */
	/* sending */
	uint8_t     me, id, tries;
	uint16_t    wait_ms, busy_ms;
	bool        waiting;                 /* msg[0..] with id is on its way */
	uint8_t     pkt[TXT_PARTS][TXT_LEN], parts;
	/* the reply to send */
	uint8_t     re_to, re_id;
	uint16_t    re_ms, re_old;           /* 0: none */
	/* the parts of a message coming in */
	uint8_t     in_from, in_id, in_have, in_total;
	char        in[TXT_PARTS][TXT_CHARS + 1u];
	/* the last messages taken, so that one sent again is answered but not shown again */
	uint8_t     seen_from[4], seen_id[4], seen_at;
	/* counts */
	bool        plain;                   /* without the radio's name in front */
	bool        quiet;                   /* no DTMF code that opens the app on the others' radios */
	uint32_t    near;                    /* when somebody was heard, who has the app open: no code needed */
	uint16_t    syncs, good, bad;
} TextCore_t;

uint32_t     TC_Random(void);
void         TC_Enter(TextCore_t *t);
void         TC_Leave(TextCore_t *t);
AppsResult_t TC_Key(TextCore_t *t, KEY_Code_t k);
void         TC_Tick(TextCore_t *t);
void         TC_Draw(TextCore_t *t, bool full);
void         TC_Say(TextCore_t *t, const char *what);
void         TC_Line(uint8_t row, const char *s, uint16_t color);
bool         TC_Idle(const TextCore_t *t);   /* nothing on its way */

#endif
