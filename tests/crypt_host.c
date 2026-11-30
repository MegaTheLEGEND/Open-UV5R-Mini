/* src/driver/crypt.c on stdin and stdout: see tests/crypt_host.mjs. Bytes in hex, "-" for none. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/driver/crypt.c"

void SYSTEM_WatchdogClear(void) { }
bool BT_LePoll(BT_LeReport_t *r) { (void)r; return false; }

static unsigned in(const char *p, uint8_t *b)
{
	unsigned n = 0, v;

	for (; sscanf(p, "%2x", &v) == 1; p += 2)
		b[n++] = (uint8_t)v;
	return n;
}

static void out(const uint8_t *b, unsigned n)
{
	while (n--)
		printf("%02x", *b++);
	printf(" ");
}

int main(void)
{
	static char l[9000], x[4][4200];
	static uint8_t k[2000], a[2000], b[2000];
	static Crypt_t w;
	uint8_t o[64], p[32], s[64];

	while (fgets(l, sizeof l, stdin)) {
		strcpy(x[3], "0");
		(void)sscanf(l + 2, "%s %s %s %s", x[0], x[1], x[2], x[3]);
		unsigned kn = in(x[0], k), an = in(x[1], a), bn = in(x[2], b), c = (unsigned)strtoul(x[3], 0, 10);
		memset(&w, 0xA5, sizeof w);
		if (*l == 'h') {
			CRYPT_Sha256(o, k, kn, a, an);
			out(o, 32);
		} else if (*l == 'm') {
			CRYPT_Hmac(o, k, a, an, b, bn);
			out(o, 32);
		} else if (*l == 'x') {
			printf("%d ", CRYPT_X25519(&w, o, k, an ? a : 0));
			out(o, 32);
		} else if (*l == 's') {
			CRYPT_Seal(k, c, a, an, b, bn);
			out(b, bn + 16);
			printf("%d ", CRYPT_Open(k, c, a, an, b, bn));
			out(b, bn);
			CRYPT_Seal(k, c, a, an, b, bn);
			b[(bn + 16) / 2] ^= 1;
			printf("%d ", CRYPT_Open(k, c, a, an, b, bn));
		} else if (*l == 'e') {
			CRYPT_EdKey(&w, k, s, p);
			CRYPT_EdSign(&w, a, an, s, p, o);
			out(p, 32);
			out(o, 64);
			printf("%d ", CRYPT_EdCheck(&w, a, an, o, p));
			o[5] ^= 1;
			printf("%d ", CRYPT_EdCheck(&w, a, an, o, p));
		}
		printf("\n");
		fflush(stdout);
	}
	return 0;
}
