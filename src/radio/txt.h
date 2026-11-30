/* Open-UV5R-Mini: text messages in the BK4819's FSK packets (app/text.c, web/extra/aestext.c; docs/TEXT.md).
 *
 * 5RM packets: 32 bytes, as the UV-5R Mini mod by jakegarrett13-afk sends them (its protocol, learned by reading; none of
 * its code is here):
 *   0     0xB5
 *   1     the sender, a random byte
 *   2     the message's number
 *   3     part << 4 | parts (1 or 2); parts 0: a reply, then 4 = the sender it answers, 5 = the number
 *   4-28  25 characters, 0 after the end
 *   29    0x5A + the sum of bytes 0-28
 *   30-31 0x55
 * and the whole packet XORed with an 8-bit LFSR (start 0xA5, polynomial 0x11D).
 *
 * AES packets (our own, research only): 32 bytes, XORed the same way:
 *   0     0xC5
 *   1-3   as above, up to 5 parts; the 8 of byte 3: passed on for somebody who missed it, not answered
 *   4-8   random
 *   9-25  17 characters, or for a reply (parts 0) its two bytes, a 0 and the answering one's name, or 0, 0, 1 and the sender and
 *         number of up to 7 messages somebody has (what is missing is wanted); encrypted with AES-128 in counter mode; the counter block is bytes 4-8,
 *         bytes 1-3, then zeros and the block number from 1
 *   26-31 the first 6 bytes of the AES-CMAC of bytes 0-25
 * Pure C; the AES block comes from the caller (tests/txt_host.py runs it on the PC with an AES of its own). */
#ifndef RADIO_TXT_H
#define RADIO_TXT_H

#include <stdbool.h>
#include <stdint.h>

#define TXT_LEN   32u                    /* bytes in a packet */
#define TXT_CHARS 25u                    /* characters in a part, at most */
#define TXT_MAX   50u                    /* characters in a message */
#define TXT_PARTS 3u                     /* TEXT: 2 of them, 72 bytes of a K5 packet */

typedef struct {
	uint8_t from, id, part, total;       /* total 0: a reply to `to`'s message `re` */
	uint8_t to, re, kind;                /* kind (AES): a TXK_; its 14 bytes are in text */
	bool    relay;                       /* AES: passed on */
	char    text[TXT_CHARS + 1u];
} TxtPkt_t;

void TXT_Scramble(uint8_t *p);           /* and back */
void TXT_Seal(const TxtPkt_t *k, uint8_t *p);
bool TXT_Open(const uint8_t *p, TxtPkt_t *k);

#define TXA_CHARS  17u
#define TXA_PARTS  5u                    /* packets in a message */
#define TXA_BODY   14u                   /* bytes after a reply's kind */
enum { TXK_REPLY, TXK_SYNC };
#define TXA_PHRASE 16u                   /* characters in a passphrase */
typedef void (*TxaBlock_t)(const uint8_t key[16], const uint8_t in[16], uint8_t out[16]);
typedef struct { uint8_t enc[16], mac[16]; } TxaKeys_t;

/* the key of a passphrase: this many turns of AES, so that guessing costs something; from it the two keys of each room */
#define TXA_ROUNDS 20000u
#define TXA_ROOMS  10u
void TXA_Master(TxaBlock_t aes, const char *phrase, uint32_t rounds, uint8_t h[16]);
void TXA_Room(TxaBlock_t aes, const uint8_t h[16], uint8_t room, TxaKeys_t *k);
void TXA_Keys(TxaBlock_t aes, const char *phrase, uint32_t rounds, TxaKeys_t *k);
void TXA_Cmac(TxaBlock_t aes, const uint8_t key[16], const uint8_t *m, unsigned n, uint8_t out[16]);
void TXA_Seal(TxaBlock_t aes, const TxaKeys_t *keys, const uint8_t nonce[5], const TxtPkt_t *k, uint8_t *p);
bool TXA_Open(TxaBlock_t aes, const TxaKeys_t *keys, const uint8_t *p, TxtPkt_t *k);

#endif
