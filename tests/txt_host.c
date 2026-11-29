/* Test of src/radio/txt.c and txtaes.c on the PC. Run by tests/txt_host.py. */
#include <stdio.h>
#include <string.h>
#include "radio/txt.h"

static int bad;
static void check(bool ok, const char *what) { bad += !ok; printf("%s  %s\n", ok ? "ok  " : "FAIL", what); }

/* a plain AES-128 block (FIPS-197), to stand in for the chip's */
static uint8_t S[256];
static uint8_t x2(uint8_t a) { return (uint8_t)(a << 1 ^ (a & 0x80 ? 0x1B : 0)); }
static void sbox(void)
{
	uint8_t p = 1, q = 1;
	do {
		uint8_t x;
		p = (uint8_t)(p ^ x2(p));
		q ^= (uint8_t)(q << 1); q ^= (uint8_t)(q << 2); q ^= (uint8_t)(q << 4);
		if (q & 0x80) q ^= 9;
		x = q;
		for (int k = 1; k < 5; k++) x ^= (uint8_t)(q << k | q >> (8 - k));
		S[p] = x ^ 0x63;
	} while (p != 1);
	S[0] = 0x63;
}
static void aes(const uint8_t key[16], const uint8_t in[16], uint8_t out[16])
{
	uint8_t w[176], s[16], m[16], r = 1;
	memcpy(w, key, 16);
	for (int i = 16; i < 176; i += 4) {
		uint8_t t[4] = { w[i - 4], w[i - 3], w[i - 2], w[i - 1] };
		if (i % 16 == 0) {
			uint8_t a = t[0];
			t[0] = S[t[1]] ^ r; t[1] = S[t[2]]; t[2] = S[t[3]]; t[3] = S[a];
			r = x2(r);
		}
		for (int k = 0; k < 4; k++) w[i + k] = w[i - 16 + k] ^ t[k];
	}
	for (int i = 0; i < 16; i++) s[i] = in[i] ^ w[i];
	for (int n = 1; n < 11; n++) {
		for (int i = 0; i < 16; i++) m[i] = S[s[(i + 4 * (i % 4)) % 16]];
		for (int c = 0; c < 16 && n < 10; c += 4) {
			uint8_t a[4], t;
			memcpy(a, m + c, 4);
			t = a[0] ^ a[1] ^ a[2] ^ a[3];
			for (int i = 0; i < 4; i++) m[c + i] = a[i] ^ t ^ x2(a[i] ^ a[(i + 1) % 4]);
		}
		for (int i = 0; i < 16; i++) s[i] = m[i] ^ w[16 * n + i];
	}
	memcpy(out, s, 16);
}

static void hex(const char *h, uint8_t *b)
{
	unsigned v;
	while (sscanf(h, "%2x", &v) == 1) { *b++ = (uint8_t)v; h += 2; }
}

int main(void)
{
	uint8_t key[16], m[64], out[16], want[16], p[TXT_LEN], q[TXT_LEN];
	static const uint8_t nonce[5] = { 9, 8, 7, 6, 5 };
	TxtPkt_t k, g;
	TxaKeys_t a, b;

	sbox();
	/* 5RM packets */
	memset(&k, 0, sizeof k);
	k.from = 0x12; k.id = 0x34; k.part = 1; k.total = 2;
	strcpy(k.text, "ABCDEFGHIJKLMNOPQRSTUVWXY");
	TXT_Seal(&k, p);
	check(p[0] == (0xB5 ^ 0xA5) && p[1] == (0x12 ^ 0x57) && p[2] == (0x34 ^ 0xAE), "scrambled: A5, 57, AE");
	check(TXT_Open(p, &g) && g.from == 0x12 && g.id == 0x34 && g.part == 1 && g.total == 2 && !strcmp(g.text, k.text), "sealed and opened, 25 characters");
	{
		bool ok = true;
		for (unsigned i = 0; i < TXT_LEN * 8; i++) {
			memcpy(q, p, TXT_LEN);
			q[i / 8] ^= (uint8_t)(1u << i % 8);
			ok &= !TXT_Open(q, &g);
		}
		check(ok, "any one bit wrong: refused");
	}
	k.total = 3;
	TXT_Seal(&k, p);
	check(!TXT_Open(p, &g), "three parts: refused");
	k.total = 2; k.part = 2;
	TXT_Seal(&k, p);
	check(!TXT_Open(p, &g), "part 3 of 2: refused");
	k.total = 0; k.part = 0; k.to = 0x56; k.re = 0x78;
	TXT_Seal(&k, p);
	check(TXT_Open(p, &g) && !g.total && g.to == 0x56 && g.re == 0x78, "a reply");

	/* AES-CMAC, RFC 4493 section 4 */
	hex("000102030405060708090a0b0c0d0e0f", key);
	hex("00112233445566778899aabbccddeeff", m);
	hex("69c4e0d86a7b0430d8cdb78070b4c55a", want);
	aes(key, m, out);
	check(!memcmp(out, want, 16), "the test's own AES");
	hex("2b7e151628aed2a6abf7158809cf4f3c", key);
	hex("6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e5130c81c46a35ce411e5fbc1191a0a52eff69f2445df4f9b17ad2b417be66c3710", m);
	{
		static const struct { unsigned n; const char *tag; } T[] = {
			{ 0, "bb1d6929e95937287fa37d129b756746" }, { 16, "070a16b46b4d4144f79bdd9dd04a287c" },
			{ 40, "dfa66747de9ae63030ca32611497c827" }, { 64, "51f0bebf7e3b9d92fc49741779363cfe" } };
		for (unsigned i = 0; i < 4; i++) {
			hex(T[i].tag, want);
			TXA_Cmac(aes, key, m, T[i].n, out);
			check(!memcmp(out, want, 16), "AES-CMAC, RFC 4493");
		}
	}

	/* encrypted packets */
	TXA_Keys(aes, "CORRECT HORSE", 1000, &a);
	TXA_Keys(aes, "CORRECT HORSF", 1000, &b);
	check(memcmp(a.enc, b.enc, 16) && memcmp(a.mac, b.mac, 16) && memcmp(a.enc, a.mac, 16), "the keys differ");
	memset(&k, 0, sizeof k);
	k.from = 1; k.id = 2; k.part = 2; k.total = 3;
	strcpy(k.text, "SEVENTEEN LETTERS");
	TXA_Seal(aes, &a, nonce, &k, p);
	check(TXA_Open(aes, &a, p, &g) && g.part == 2 && g.total == 3 && !strcmp(g.text, k.text), "sealed and opened, 17 characters");
	check(!TXA_Open(aes, &b, p, &g), "another passphrase: refused");
	{
		bool ok = true;
		for (unsigned i = 0; i < TXT_LEN * 8; i++) {
			memcpy(q, p, TXT_LEN);
			q[i / 8] ^= (uint8_t)(1u << i % 8);
			ok &= !TXA_Open(aes, &a, q, &g);
		}
		check(ok, "any one bit changed: refused");
	}
	check(!TXT_Open(p, &g), "not a 5RM packet");
	k.id = 3;
	TXA_Seal(aes, &a, nonce, &k, q);
	TXT_Scramble(p);
	TXT_Scramble(q);
	check(memcmp(p + 9, q + 9, 17) != 0, "the same text under another number looks different");
	k.total = 0; k.part = 0; k.to = 7; k.re = 8;
	TXA_Seal(aes, &a, nonce, &k, p);
	check(TXA_Open(aes, &a, p, &g) && !g.total && g.to == 7 && g.re == 8, "a reply");
	k.kind = TXK_SYNC;
	for (unsigned i = 0; i < TXA_BODY; i++)
		k.text[i] = (char)(0xF0 + i);
	TXA_Seal(aes, &a, nonce, &k, p);
	check(TXA_Open(aes, &a, p, &g) && g.kind == TXK_SYNC && !memcmp(g.text, k.text, TXA_BODY), "what somebody has, 14 bytes");
	memset(&k, 0, sizeof k);
	k.from = 9; k.id = 2; k.part = 1; k.total = 3; k.relay = true;
	strcpy(k.text, "PASSED ON");
	TXA_Seal(aes, &a, nonce, &k, p);
	check(TXA_Open(aes, &a, p, &g) && g.relay && g.part == 1 && g.total == 3 && !strcmp(g.text, "PASSED ON"), "passed on");
	{
		uint8_t h[16];
		TxaKeys_t r0, r3;
		TXA_Master(aes, "CORRECT HORSE", 1000, h);
		TXA_Room(aes, h, 0, &r0);
		TXA_Room(aes, h, 3, &r3);
		check(!memcmp(&r0, &a, sizeof a) && memcmp(r3.enc, r0.enc, 16) && memcmp(r3.mac, r0.mac, 16), "each room its own keys");
		check(!TXA_Open(aes, &r3, p, &g), "another room: refused");
	}
	printf(bad ? "%d FAILED\n" : "txt_host: all passed\n", bad);
	return bad != 0;
}
