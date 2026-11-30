/* Open-UV5R-Mini: encrypted text message packets (research only). See radio/txt.h. Our own code: AES-128 in counter mode
 * (NIST SP 800-38A) and AES-CMAC (RFC 4493). */
#include "radio/txt.h"

#define MAGIC_A 0xC5u
#define AT_TEXT 9u
#define AT_TAG  26u
#define TAG     6u

static void xor16(uint8_t *a, const uint8_t *b)
{
	for (unsigned i = 0; i < 16u; i++)
		a[i] ^= b[i];
}

static void twice(uint8_t *a)            /* a subkey: times x in GF(2^128) */
{
	uint8_t top = a[0] & 0x80u;

	for (unsigned i = 0; i < 16u; i++)
		a[i] = (uint8_t)(a[i] << 1 | (i < 15u ? a[i + 1u] >> 7 : 0));
	if (top)
		a[15] ^= 0x87u;
}

void TXA_Cmac(TxaBlock_t aes, const uint8_t key[16], const uint8_t *m, unsigned n, uint8_t out[16])
{
	uint8_t sub[16], x[16], b[16];

	__builtin_memset(x, 0, 16);
	aes(key, x, sub);
	twice(sub);
	while (n > 16u) {
		xor16(x, m);
		aes(key, x, b);
		__builtin_memcpy(x, b, 16);
		m += 16;
		n -= 16u;
	}
	__builtin_memset(b, 0, 16);
	__builtin_memcpy(b, m, n);
	if (n < 16u) {
		b[n] = 0x80;
		twice(sub);
	}
	xor16(b, sub);
	xor16(x, b);
	aes(key, x, out);
}

void TXA_Master(TxaBlock_t aes, const char *phrase, uint32_t rounds, uint8_t h[16])
{
	uint8_t p[16], t[16];

	__builtin_memset(p, 0, 16);
	for (unsigned i = 0; i < TXA_PHRASE && phrase[i]; i++)
		p[i] = (uint8_t)phrase[i];
	__builtin_memcpy(h, "OPEN-UV5R TEXT 1", 16);
	for (uint32_t i = 0; i < rounds; i++) {      /* added to itself, so it can't be run backwards */
		aes(p, h, t);
		xor16(h, t);
	}
	__builtin_memset(p, 0, 16);
	__builtin_memset(t, 0, 16);
}

void TXA_Room(TxaBlock_t aes, const uint8_t h[16], uint8_t room, TxaKeys_t *k)
{
	uint8_t t[16];

	__builtin_memset(t, 0, 16);
	t[14] = room;
	t[15] = 1;
	aes(h, t, k->enc);
	t[15] = 2;
	aes(h, t, k->mac);
}

void TXA_Keys(TxaBlock_t aes, const char *phrase, uint32_t rounds, TxaKeys_t *k)
{
	uint8_t h[16];

	TXA_Master(aes, phrase, rounds, h);
	TXA_Room(aes, h, 0, k);
	__builtin_memset(h, 0, 16);
}

static void ctr(TxaBlock_t aes, const uint8_t *key, uint8_t *p)
{
	uint8_t c[16], s[16];

	__builtin_memset(c, 0, 16);
	__builtin_memcpy(c, p + 4, 5);
	__builtin_memcpy(c + 5, p + 1, 3);
	for (unsigned i = 0; i < TXA_CHARS; i++) {
		if (!(i & 15u)) {
			c[15] = (uint8_t)(1u + i / 16u);
			aes(key, c, s);
		}
		p[AT_TEXT + i] ^= s[i & 15u];
	}
}

void TXA_Seal(TxaBlock_t aes, const TxaKeys_t *keys, const uint8_t nonce[5], const TxtPkt_t *k, uint8_t *p)
{
	uint8_t tag[16];

	p[0] = MAGIC_A;
	p[1] = k->from;
	p[2] = k->id;
	p[3] = (uint8_t)(k->part << 4 | (k->relay ? 8u : 0) | k->total);
	__builtin_memcpy(p + 4, nonce, 5);
	__builtin_memset(p + AT_TEXT, 0, TXA_CHARS);
	if (!k->total) {
		p[AT_TEXT] = k->to;
		p[AT_TEXT + 1u] = k->re;
		p[AT_TEXT + 2u] = k->kind;
		__builtin_memcpy(p + AT_TEXT + 3, k->text, TXA_BODY);
	} else
		for (unsigned i = 0; i < TXA_CHARS && k->text[i]; i++)
			p[AT_TEXT + i] = (uint8_t)k->text[i];
	ctr(aes, keys->enc, p);
	TXA_Cmac(aes, keys->mac, p, AT_TAG, tag);
	__builtin_memcpy(p + AT_TAG, tag, TAG);
	TXT_Scramble(p);
}

bool TXA_Open(TxaBlock_t aes, const TxaKeys_t *keys, const uint8_t *in, TxtPkt_t *k)
{
	uint8_t p[TXT_LEN], tag[16], bad = 0;
	unsigned i;

	__builtin_memcpy(p, in, TXT_LEN);
	TXT_Scramble(p);
	if (p[0] != MAGIC_A)
		return false;
	TXA_Cmac(aes, keys->mac, p, AT_TAG, tag);
	for (i = 0; i < TAG; i++)
		bad |= (uint8_t)(p[AT_TAG + i] ^ tag[i]);
	if (bad)
		return false;
	ctr(aes, keys->enc, p);
	k->from = p[1];
	k->id = p[2];
	k->part = p[3] >> 4;
	k->total = p[3] & 7u;
	k->relay = (p[3] & 8u) != 0;
	k->to = p[AT_TEXT];
	k->re = p[AT_TEXT + 1u];
	k->kind = p[AT_TEXT + 2u];
	if (!k->total) {
		__builtin_memcpy(k->text, p + AT_TEXT + 3, TXA_BODY);
		return true;
	}
	if (k->total > TXA_PARTS || k->part >= k->total)
		return false;
	for (i = 0; i < TXA_CHARS && p[AT_TEXT + i]; i++)
		k->text[i] = p[AT_TEXT + i] < 0x20u || p[AT_TEXT + i] > 0x7Eu ? '?' : (char)p[AT_TEXT + i];
	k->text[i] = 0;
	return true;
}
