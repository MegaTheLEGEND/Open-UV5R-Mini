/* Open-UV5R-Mini: cryptography for the apps (driver/crypt.c). Software; a curve multiplication takes some tenths of a second. */
#ifndef DRIVER_CRYPT_H
#define DRIVER_CRYPT_H

#include <stdbool.h>
#include <stdint.h>

typedef struct { uint32_t x[8], y[8], z[8], t[8]; } CryptPoint_t;
/* the workspace, in the caller's RAM: nothing in it is kept from one call to the next */
typedef struct {
	uint64_t     h[8], w[16];
	uint8_t      blk[128];
	uint16_t     blk_n;
	uint32_t     blk_all;
	uint32_t     ta[8], tb[8], tc[8], td[8], te[8], tf[8], tg[8], th[8];
	CryptPoint_t q, sum;
} Crypt_t;

/* of a, then b (either may be empty) */
void CRYPT_Sha256(uint8_t out[32], const uint8_t *a, unsigned an, const uint8_t *b, unsigned bn);
void CRYPT_Hmac(uint8_t out[32], const uint8_t key[32], const uint8_t *a, unsigned an, const uint8_t *b, unsigned bn);
/* Ed25519 */
void CRYPT_EdKey(Crypt_t *w, const uint8_t seed[32], uint8_t secret[64], uint8_t pub[32]);
void CRYPT_EdSign(Crypt_t *w, const uint8_t *m, unsigned n, const uint8_t secret[64], const uint8_t pub[32], uint8_t sig[64]);
bool CRYPT_EdCheck(Crypt_t *w, const uint8_t *m, unsigned n, const uint8_t sig[64], const uint8_t key[32]);
/* X25519. point 0: the base point, which gives the public key. false: the result is 0, not to be used */
bool CRYPT_X25519(Crypt_t *w, uint8_t out[32], const uint8_t secret[32], const uint8_t *point);
/* ChaCha20-Poly1305 in place: p has n bytes, then 16 of the tag. Open, false: not genuine, p is as it was */
void CRYPT_Seal(const uint8_t key[32], uint32_t nonce, const uint8_t *ad, unsigned an, uint8_t *p, unsigned n);
bool CRYPT_Open(const uint8_t key[32], uint32_t nonce, const uint8_t *ad, unsigned an, uint8_t *p, unsigned n);

#endif
