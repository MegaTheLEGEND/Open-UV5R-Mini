/* Open-UV5R-Mini: see driver/crypt.h. Our own, after FIPS 180-4, RFC 8032, 7748 and 8439. The multiplications keep Bluetooth and the
 * watchdog going; the workspace is the caller's because the stack is small. */
#include "bt/bt.h"
#include "driver/crypt.h"
#include "driver/system.h"
#include "platform/jl_sdk/bt_le.h"

/* in parentheses: a C library may define memcpy and memset as macros (macOS's <string.h> does, which the PC tests include first) */
void *(memcpy)(void *to, const void *from, __SIZE_TYPE__ n);
void *(memset)(void *to, int v, __SIZE_TYPE__ n);

typedef uint32_t u32;
typedef uint64_t u64;
typedef u32 Fe[8];                    /* a number mod 2^255 - 19, least significant first, below 2^256 */
typedef CryptPoint_t Ge;
static Crypt_t *C;                    /* the caller's, while one runs */

/* ---- SHA-512 */

static const u64 K512[80] = {
	0x428A2F98D728AE22u, 0x7137449123EF65CDu, 0xB5C0FBCFEC4D3B2Fu, 0xE9B5DBA58189DBBCu, 0x3956C25BF348B538u,
	0x59F111F1B605D019u, 0x923F82A4AF194F9Bu, 0xAB1C5ED5DA6D8118u, 0xD807AA98A3030242u, 0x12835B0145706FBEu,
	0x243185BE4EE4B28Cu, 0x550C7DC3D5FFB4E2u, 0x72BE5D74F27B896Fu, 0x80DEB1FE3B1696B1u, 0x9BDC06A725C71235u,
	0xC19BF174CF692694u, 0xE49B69C19EF14AD2u, 0xEFBE4786384F25E3u, 0x0FC19DC68B8CD5B5u, 0x240CA1CC77AC9C65u,
	0x2DE92C6F592B0275u, 0x4A7484AA6EA6E483u, 0x5CB0A9DCBD41FBD4u, 0x76F988DA831153B5u, 0x983E5152EE66DFABu,
	0xA831C66D2DB43210u, 0xB00327C898FB213Fu, 0xBF597FC7BEEF0EE4u, 0xC6E00BF33DA88FC2u, 0xD5A79147930AA725u,
	0x06CA6351E003826Fu, 0x142929670A0E6E70u, 0x27B70A8546D22FFCu, 0x2E1B21385C26C926u, 0x4D2C6DFC5AC42AEDu,
	0x53380D139D95B3DFu, 0x650A73548BAF63DEu, 0x766A0ABB3C77B2A8u, 0x81C2C92E47EDAEE6u, 0x92722C851482353Bu,
	0xA2BFE8A14CF10364u, 0xA81A664BBC423001u, 0xC24B8B70D0F89791u, 0xC76C51A30654BE30u, 0xD192E819D6EF5218u,
	0xD69906245565A910u, 0xF40E35855771202Au, 0x106AA07032BBD1B8u, 0x19A4C116B8D2D0C8u, 0x1E376C085141AB53u,
	0x2748774CDF8EEB99u, 0x34B0BCB5E19B48A8u, 0x391C0CB3C5C95A63u, 0x4ED8AA4AE3418ACBu, 0x5B9CCA4F7763E373u,
	0x682E6FF3D6B2B8A3u, 0x748F82EE5DEFB2FCu, 0x78A5636F43172F60u, 0x84C87814A1F0AB72u, 0x8CC702081A6439ECu,
	0x90BEFFFA23631E28u, 0xA4506CEBDE82BDE9u, 0xBEF9A3F7B2C67915u, 0xC67178F2E372532Bu, 0xCA273ECEEA26619Cu,
	0xD186B8C721C0C207u, 0xEADA7DD6CDE0EB1Eu, 0xF57D4F7FEE6ED178u, 0x06F067AA72176FBAu, 0x0A637DC5A2C898A6u,
	0x113F9804BEF90DAEu, 0x1B710B35131C471Bu, 0x28DB77F523047D84u, 0x32CAAB7B40C72493u, 0x3C9EBE0A15C9BEBCu,
	0x431D67C49C100D4Cu, 0x4CC5D4BECB3E42B6u, 0x597F299CFC657E2Au, 0x5FCB6FAB3AD6FAECu, 0x6C44198C4A475817u,
};
static const u64 H512[8] = { 0x6A09E667F3BCC908u, 0xBB67AE8584CAA73Bu, 0x3C6EF372FE94F82Bu, 0xA54FF53A5F1D36F1u, 0x510E527FADE682D1u, 0x9B05688C2B3E6C1Fu, 0x1F83D9ABFB41BD6Bu, 0x5BE0CD19137E2179u };

static u64 ror(u64 x, int n) { return x >> n | x << (64 - n); }

static __attribute__((noinline)) void sha_block(void)
{
	u64 s[8], *w = C->w;

	for (int i = 0; i < 16; i++) {
		w[i] = 0;
		for (int j = 0; j < 8; j++)
			w[i] = w[i] << 8 | C->blk[8 * i + j];
	}
	for (int i = 0; i < 8; i++)
		s[i] = C->h[i];
	for (int i = 0; i < 80; i++) {
		if (i >= 16) {
			u64 a = w[(i + 1) & 15], b = w[(i + 14) & 15];
			w[i & 15] += (ror(a, 1) ^ ror(a, 8) ^ a >> 7) + w[(i + 9) & 15] + (ror(b, 19) ^ ror(b, 61) ^ b >> 6);
		}
		u64 t1 = s[7] + (ror(s[4], 14) ^ ror(s[4], 18) ^ ror(s[4], 41)) + ((s[4] & s[5]) ^ (~s[4] & s[6])) + K512[i] + w[i & 15];
		u64 t2 = (ror(s[0], 28) ^ ror(s[0], 34) ^ ror(s[0], 39)) + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
		for (int j = 7; j; j--)
			s[j] = s[j - 1];
		s[4] += t1;
		s[0] = t1 + t2;
	}
	for (int i = 0; i < 8; i++)
		C->h[i] += s[i];
}

static void sha_start(void)
{
	for (int i = 0; i < 8; i++)
		C->h[i] = H512[i];
	C->blk_n = 0;
	C->blk_all = 0;
}

static void sha_add(const uint8_t *p, unsigned n)
{
	C->blk_all += n;
	while (n--) {
		C->blk[C->blk_n++] = *p++;
		if (C->blk_n == 128) {
			sha_block();
			C->blk_n = 0;
		}
	}
}

static void sha_end(uint8_t out[64])
{
	static const uint8_t first = 0x80, none = 0;
	u32 bits = C->blk_all * 8u;

	sha_add(&first, 1);
	while (C->blk_n != 112)
		sha_add(&none, 1);
	for (int i = 112; i < 124; i++)
		C->blk[i] = 0;
	for (int i = 0; i < 4; i++)
		C->blk[124 + i] = (uint8_t)(bits >> (24 - 8 * i));
	sha_block();
	for (int i = 0; i < 64; i++)
		out[i] = (uint8_t)(C->h[i / 8] >> (56 - 8 * (i & 7)));
}

/* SHA-256: its constants are the top halves of SHA-512's */
typedef struct { u32 h[8], all; uint8_t blk[64]; } Sha_t;
#define R32(x, n) ((x) >> (n) | (x) << (32 - (n)))

static __attribute__((noinline)) void sha2_block(Sha_t *c)
{
	u32 s[8], w[16];

	for (int i = 0; i < 16; i++)
		w[i] = (u32)c->blk[4 * i] << 24 | (u32)c->blk[4 * i + 1] << 16 | (u32)c->blk[4 * i + 2] << 8 | c->blk[4 * i + 3];
	for (int i = 0; i < 8; i++)
		s[i] = c->h[i];
	for (int i = 0; i < 64; i++) {
		if (i >= 16) {
			u32 a = w[(i + 1) & 15], b = w[(i + 14) & 15];
			w[i & 15] += (R32(a, 7) ^ R32(a, 18) ^ a >> 3) + w[(i + 9) & 15] + (R32(b, 17) ^ R32(b, 19) ^ b >> 10);
		}
		u32 t1 = s[7] + (R32(s[4], 6) ^ R32(s[4], 11) ^ R32(s[4], 25)) + ((s[4] & s[5]) ^ (~s[4] & s[6])) + (u32)(K512[i] >> 32) + w[i & 15];
		u32 t2 = (R32(s[0], 2) ^ R32(s[0], 13) ^ R32(s[0], 22)) + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
		for (int j = 7; j; j--)
			s[j] = s[j - 1];
		s[4] += t1;
		s[0] = t1 + t2;
	}
	for (int i = 0; i < 8; i++)
		c->h[i] += s[i];
}

static void sha2_start(Sha_t *c)
{
	for (int i = 0; i < 8; i++)
		c->h[i] = (u32)(H512[i] >> 32);
	c->all = 0;
}

static void sha2_add(Sha_t *c, const uint8_t *p, unsigned n)
{
	while (n--) {
		c->blk[c->all++ & 63u] = *p++;
		if (!(c->all & 63u))
			sha2_block(c);
	}
}

static void sha2_end(Sha_t *c, uint8_t out[32])
{
	u32 bits = c->all * 8u;
	uint8_t b = 0x80;

	do {
		sha2_add(c, &b, 1);
		b = 0;
	} while ((c->all & 63u) != 56);
	for (int i = 0; i < 4; i++) {
		c->blk[56 + i] = 0;                     /* less than 2^29 bytes */
		c->blk[60 + i] = (uint8_t)(bits >> (24 - 8 * i));
	}
	sha2_block(c);
	for (int i = 0; i < 32; i++)
		out[i] = (uint8_t)(c->h[i / 4] >> (24 - 8 * (i & 3)));
}

void CRYPT_Sha256(uint8_t out[32], const uint8_t *a, unsigned an, const uint8_t *b, unsigned bn)
{
	Sha_t c;

	sha2_start(&c);
	sha2_add(&c, a, an);
	sha2_add(&c, b, bn);
	sha2_end(&c, out);
}

void CRYPT_Hmac(uint8_t out[32], const uint8_t key[32], const uint8_t *a, unsigned an, const uint8_t *b, unsigned bn)
{
	uint8_t k[64];
	Sha_t c;

	for (int i = 0; i < 64; i++)
		k[i] = (i < 32 ? key[i] : 0) ^ 0x36;
	sha2_start(&c);
	sha2_add(&c, k, 64);
	sha2_add(&c, a, an);
	sha2_add(&c, b, bn);
	sha2_end(&c, out);
	for (int i = 0; i < 64; i++)
		k[i] ^= 0x36 ^ 0x5C;
	sha2_start(&c);
	sha2_add(&c, k, 64);
	sha2_add(&c, out, 32);
	sha2_end(&c, out);
}

/* ---- numbers mod 2^255 - 19 (2^256 is 38) */

static const Fe F0 = { 0 }, F1 = { 1 };
static const Fe FD  = { 0x135978A3, 0x75EB4DCA, 0x4141D8AB, 0x00700A4D, 0x7779E898, 0x8CC74079, 0x2B6FFE73, 0x52036CEE };
static const Fe FD2 = { 0x26B2F159, 0xEBD69B94, 0x8283B156, 0x00E0149A, 0xEEF3D130, 0x198E80F2, 0x56DFFCE7, 0x2406D9DC };
static const Fe FI  = { 0x4A0EA0B0, 0xC4EE1B27, 0xAD2FE478, 0x2F431806, 0x3DFBD7A7, 0x2B4D0099, 0x4FC1DF0B, 0x2B832480 };         /* the square root of -1 */
static const Ge GB  = {
	{ 0x8F25D51A, 0xC9562D60, 0x9525A7B2, 0x692CC760, 0xFDD6DC5C, 0xC0A4E231, 0xCD6E53FE, 0x216936D3 },
	{ 0x66666658, 0x66666666, 0x66666666, 0x66666666, 0x66666666, 0x66666666, 0x66666666, 0x66666666 },
	{ 1 },
	{ 0xA5B7DDA3, 0x6DDE8AB3, 0x775152F5, 0x20F09F80, 0x64ABE37D, 0x66EA4E8E, 0xD78B7665, 0x67875F0F },
};
static const Fe ORDER = { 0x5CF5D3ED, 0x5812631A, 0xA2F79CD6, 0x14DEF9DE, 0x00000000, 0x00000000, 0x00000000, 0x10000000 };

static void f_copy(Fe r, const Fe a) { memcpy(r, a, 32); }

static void f_fold(Fe r, u32 c)                /* r + c * 2^256 */
{
	while (c) {
		u64 v = (u64)c * 38u;
		for (int i = 0; i < 8; i++) {
			v += r[i];
			r[i] = (u32)v;
			v >>= 32;
		}
		c = (u32)v;
	}
}

static void f_add(Fe r, const Fe a, const Fe b)
{
	u64 v = 0;

	for (int i = 0; i < 8; i++) {
		v += (u64)a[i] + b[i];
		r[i] = (u32)v;
		v >>= 32;
	}
	f_fold(r, (u32)v);
}

static void f_sub(Fe r, const Fe a, const Fe b)
{
	u32 borrow = 0;

	for (int i = 0; i < 8; i++) {
		u64 v = (u64)a[i] - b[i] - borrow;
		r[i] = (u32)v;
		borrow = (u32)(v >> 32) & 1u;
	}
	while (borrow) {                            /* 2^256 too much: 38 */
		borrow = 0;
		u32 take = 38;
		for (int i = 0; i < 8; i++) {
			u64 v = (u64)r[i] - take - borrow;
			r[i] = (u32)v;
			borrow = (u32)(v >> 32) & 1u;
			take = 0;
		}
	}
}

static __attribute__((noinline)) void mul8(u32 t[16], const u32 a[8], const u32 b[8])
{
	for (int i = 0; i < 8; i++)
		t[i] = 0;
	for (int i = 0; i < 8; i++) {
		u32 c = 0;
		for (int j = 0; j < 8; j++) {
			u64 v = (u64)a[i] * b[j] + t[i + j] + c;
			t[i + j] = (u32)v;
			c = (u32)(v >> 32);
		}
		t[i + 8] = c;
	}
}

static __attribute__((noinline)) void f_mul(Fe r, const Fe a, const Fe b)
{
	u32 t[16];
	u64 v = 0;

	mul8(t, a, b);
	for (int i = 0; i < 8; i++) {
		v += (u64)t[i + 8] * 38u + t[i];
		r[i] = (u32)v;
		v >>= 32;
	}
	f_fold(r, (u32)v);
}

static void f_pack(uint8_t out[32], const Fe a)
{
	Fe r, s;

	f_copy(r, a);
	for (int n = 0; n < 2; n++) {               /* below 2^255 (+ a little), then below 2^255 */
		u64 v = (u64)(r[7] >> 31) * 19u;
		r[7] &= 0x7FFFFFFFu;
		for (int i = 0; i < 8; i++) {
			v += r[i];
			r[i] = (u32)v;
			v >>= 32;
		}
	}
	u64 v = 19;                                 /* p or more: r + 19 has bit 255 */
	for (int i = 0; i < 8; i++) {
		v += r[i];
		s[i] = (u32)v;
		v >>= 32;
	}
	if (s[7] >> 31) {
		s[7] &= 0x7FFFFFFFu;
		f_copy(r, s);
	}
	for (int i = 0; i < 32; i++)
		out[i] = (uint8_t)(r[i / 4] >> (8 * (i & 3)));
}

static bool f_same(const Fe a, const Fe b)
{
	uint8_t x[32], y[32];
	int d = 0;

	f_pack(x, a);
	f_pack(y, b);
	for (int i = 0; i < 32; i++)
		d |= x[i] ^ y[i];
	return !d;
}

/* a to the power of 2^n - 1 with some bits out: p - 2 (the inverse; n 254, bits 2 and 4) or 2^252 - 3 (n 251, bit 1) */
static void f_pow(Fe r, const Fe a, int top, int out1, int out2)
{
	Fe x;

	f_copy(x, a);
	for (int i = top; i >= 0; i--) {
		f_mul(x, x, x);
		if (i != out1 && i != out2)
			f_mul(x, x, a);
	}
	f_copy(r, x);
}

/* ---- the curve and Ed25519 */

static __attribute__((noinline)) void g_add(Ge *p, const Ge *q)  /* also p + p */
{
	f_sub(C->ta, p->y, p->x);
	f_sub(C->tb, q->y, q->x);
	f_mul(C->ta, C->ta, C->tb);
	f_add(C->tb, p->y, p->x);
	f_add(C->tc, q->y, q->x);
	f_mul(C->tb, C->tb, C->tc);
	f_mul(C->tc, p->t, q->t);
	f_mul(C->tc, C->tc, FD2);
	f_mul(C->td, p->z, q->z);
	f_add(C->td, C->td, C->td);
	f_sub(C->te, C->tb, C->ta);
	f_sub(C->tf, C->td, C->tc);
	f_add(C->tg, C->td, C->tc);
	f_add(C->th, C->tb, C->ta);
	f_mul(p->x, C->te, C->tf);
	f_mul(p->y, C->th, C->tg);
	f_mul(p->z, C->tg, C->tf);
	f_mul(p->t, C->te, C->th);
}

/* C->sum = [a] B + [b] C->q (b may be 0: none) */
static void g_mul(const uint8_t a[32], const uint8_t *b)
{
	BT_LeReport_t none;

	memset(&C->sum, 0, sizeof C->sum);
	C->sum.y[0] = C->sum.z[0] = 1;
	for (int i = 255; i >= 0; i--) {
		g_add(&C->sum, &C->sum);
		if (a[i / 8] >> (i & 7) & 1)
			g_add(&C->sum, &GB);
		if (b && b[i / 8] >> (i & 7) & 1)
			g_add(&C->sum, &C->q);
		if (!(i & 15)) {                        /* it takes a while: the Bluetooth link goes on meanwhile */
			SYSTEM_WatchdogClear();
			(void)BT_LePoll(&none);
		}
	}
}

static void g_pack(uint8_t out[32], const Ge *p)
{
	uint8_t x[32];

	f_pow(C->ta, p->z, 253, 2, 4);
	f_mul(C->tb, p->x, C->ta);
	f_mul(C->tc, p->y, C->ta);
	f_pack(x, C->tb);
	f_pack(out, C->tc);
	out[31] ^= (uint8_t)((x[0] & 1u) << 7);
}

/* C->q = minus the point in[]; false: it is none */
static bool g_unpack_neg(const uint8_t in[32])
{
	Ge *r = &C->q;

	for (int i = 0; i < 8; i++)
		r->y[i] = (u32)in[4 * i] | (u32)in[4 * i + 1] << 8 | (u32)in[4 * i + 2] << 16 | (u32)in[4 * i + 3] << 24;
	r->y[7] &= 0x7FFFFFFFu;
	f_copy(r->z, F1);
	f_mul(C->ta, r->y, r->y);                   /* x2 = (y2 - 1) / (d y2 + 1) */
	f_mul(C->tb, C->ta, FD);
	f_sub(C->ta, C->ta, F1);                    /* ta: above, tb: below */
	f_add(C->tb, C->tb, F1);
	f_mul(C->tc, C->tb, C->tb);                 /* tb^2 */
	f_mul(C->td, C->tc, C->tb);                 /* tb^3 */
	f_mul(C->te, C->tc, C->td);                 /* tb^5 */
	f_mul(C->te, C->te, C->tc);                 /* tb^7 */
	f_mul(C->te, C->te, C->ta);
	f_pow(C->te, C->te, 250, 1, 1);
	f_mul(C->te, C->te, C->ta);
	f_mul(r->x, C->te, C->td);                  /* ta tb^3 (ta tb^7)^(2^252 - 3) */
	f_mul(C->tc, r->x, r->x);
	f_mul(C->tc, C->tc, C->tb);
	if (!f_same(C->tc, C->ta))
		f_mul(r->x, r->x, FI);
	f_mul(C->tc, r->x, r->x);
	f_mul(C->tc, C->tc, C->tb);
	if (!f_same(C->tc, C->ta))
		return false;
	uint8_t b[32];
	f_pack(b, r->x);
	if ((b[0] & 1u) == in[31] >> 7)
		f_sub(r->x, F0, r->x);
	f_mul(r->t, r->x, r->y);
	return true;
}

static bool scalar_small(const u32 s[8])       /* below the order */
{
	for (int i = 7; i >= 0; i--)
		if (s[i] != ORDER[i])
			return s[i] < ORDER[i];
	return false;
}

/* the remainder of 512 bits, a bit at a time */
static void scalar_mod(uint8_t out[32], const u32 x[16])
{
	u32 r[8] = { 0 };

	for (int i = 511; i >= 0; i--) {
		for (int j = 7; j; j--)
			r[j] = r[j] << 1 | r[j - 1] >> 31;
		r[0] = r[0] << 1 | (x[i / 32] >> (i & 31) & 1u);
		if (!scalar_small(r)) {
			u32 borrow = 0;
			for (int j = 0; j < 8; j++) {
				u64 v = (u64)r[j] - ORDER[j] - borrow;
				r[j] = (u32)v;
				borrow = (u32)(v >> 32) & 1u;
			}
		}
	}
	for (int i = 0; i < 32; i++)
		out[i] = (uint8_t)(r[i / 4] >> (8 * (i & 3)));
}

static void words(u32 *w, const uint8_t *b, int n)
{
	for (int i = 0; i < n; i++)
		w[i] = (u32)b[4 * i] | (u32)b[4 * i + 1] << 8 | (u32)b[4 * i + 2] << 16 | (u32)b[4 * i + 3] << 24;
}

static void hash_mod(uint8_t out[32])          /* the hash's end, mod the order */
{
	uint8_t h[64];
	u32 x[16];

	sha_end(h);
	words(x, h, 16);
	scalar_mod(out, x);
}

void CRYPT_EdKey(Crypt_t *w, const uint8_t seed[32], uint8_t secret[64], uint8_t pub[32])
{
	C = w;
	sha_start();
	sha_add(seed, 32);
	sha_end(secret);
	secret[0] &= 248u;
	secret[31] = (uint8_t)((secret[31] & 63u) | 64u);
	g_mul(secret, 0);
	g_pack(pub, &C->sum);
}

void CRYPT_EdSign(Crypt_t *w, const uint8_t *m, unsigned n, const uint8_t secret[64], const uint8_t pub[32], uint8_t sig[64])
{
	uint8_t r[32], k[32];
	u32 a[8], b[8], t[16];
	u64 v = 0;

	C = w;
	sha_start();
	sha_add(secret + 32, 32);
	sha_add(m, n);
	hash_mod(r);
	g_mul(r, 0);
	g_pack(sig, &C->sum);
	sha_start();
	sha_add(sig, 32);
	sha_add(pub, 32);
	sha_add(m, n);
	hash_mod(k);
	words(a, k, 8);
	words(b, secret, 8);
	mul8(t, a, b);
	words(a, r, 8);
	for (int i = 0; i < 16; i++) {
		v += (u64)t[i] + (i < 8 ? a[i] : 0u);
		t[i] = (u32)v;
		v >>= 32;
	}
	scalar_mod(sig + 32, t);
}

bool CRYPT_EdCheck(Crypt_t *w, const uint8_t *m, unsigned n, const uint8_t sig[64], const uint8_t key[32])
{
	uint8_t k[32], r[32];
	u32 s[8];
	int d = 0;

	C = w;
	words(s, sig + 32, 8);
	if (!scalar_small(s) || !g_unpack_neg(key))
		return false;
	sha_start();
	sha_add(sig, 32);
	sha_add(key, 32);
	sha_add(m, n);
	hash_mod(k);
	g_mul(sig + 32, k);
	g_pack(r, &C->sum);
	for (int i = 0; i < 32; i++)
		d |= r[i] ^ sig[i];
	return !d;
}

/* ---- X25519 (RFC 7748) */

static const Fe A24 = { 121665 };

bool CRYPT_X25519(Crypt_t *w, uint8_t out[32], const uint8_t secret[32], const uint8_t *point)
{
	BT_LeReport_t none;
	u32 *x1 = w->q.x, *x2 = w->sum.x, *z2 = w->sum.y, *x3 = w->sum.z, *z3 = w->sum.t, was = 0;
	int d = 0;

	C = w;
	f_copy(x1, F0);
	if (point)
		words(x1, point, 8);
	else
		x1[0] = 9;
	x1[7] &= 0x7FFFFFFFu;
	f_copy(x2, F1);
	f_copy(z2, F0);
	f_copy(x3, x1);
	f_copy(z3, F1);
	for (int i = 254; i >= 0; i--) {
		u32 bit = i == 254 ? 1u : i < 3 ? 0u : (u32)secret[i / 8] >> (i & 7) & 1u, swap = 0u - (bit ^ was);
		was = bit;
		for (int j = 0; j < 8; j++) {           /* the same steps whatever the key */
			u32 v = (x2[j] ^ x3[j]) & swap;
			x2[j] ^= v;
			x3[j] ^= v;
			v = (z2[j] ^ z3[j]) & swap;
			z2[j] ^= v;
			z3[j] ^= v;
		}
		f_add(w->ta, x2, z2);                   /* A */
		f_sub(w->tb, x2, z2);                   /* B */
		f_add(w->tc, x3, z3);                   /* C */
		f_sub(w->td, x3, z3);                   /* D */
		f_mul(w->td, w->td, w->ta);             /* DA */
		f_mul(w->tc, w->tc, w->tb);             /* CB */
		f_mul(w->ta, w->ta, w->ta);             /* AA */
		f_mul(w->tb, w->tb, w->tb);             /* BB */
		f_add(x3, w->td, w->tc);
		f_mul(x3, x3, x3);
		f_sub(z3, w->td, w->tc);
		f_mul(z3, z3, z3);
		f_mul(z3, z3, x1);
		f_mul(x2, w->ta, w->tb);
		f_sub(w->tb, w->ta, w->tb);             /* E */
		f_mul(z2, w->tb, A24);
		f_add(z2, z2, w->ta);
		f_mul(z2, z2, w->tb);
		if (!(i & 15)) {
			SYSTEM_WatchdogClear();
			(void)BT_LePoll(&none);
		}
	}
	f_pow(w->ta, z2, 253, 2, 4);                /* the last bits are 0: nothing left to swap */
	f_mul(w->tb, x2, w->ta);
	f_pack(out, w->tb);
	for (int i = 0; i < 32; i++)
		d |= out[i];
	return d != 0;
}

/* ---- ChaCha20-Poly1305 (RFC 8439). The nonce is a counter: 4 times 0, then 8 bytes, least significant first */

static __attribute__((noinline)) void chacha(uint8_t out[64], const uint8_t key[32], u32 count, u32 nonce)
{
	static const uint8_t QUARTER[8][4] = { { 0, 4, 8, 12 }, { 1, 5, 9, 13 }, { 2, 6, 10, 14 }, { 3, 7, 11, 15 },
	                                       { 0, 5, 10, 15 }, { 1, 6, 11, 12 }, { 2, 7, 8, 13 }, { 3, 4, 9, 14 } };
	u32 s[16], x[16];

	s[0] = 0x61707865;
	s[1] = 0x3320646E;
	s[2] = 0x79622D32;
	s[3] = 0x6B206574;
	words(s + 4, key, 8);
	s[12] = count;
	s[13] = 0;
	s[14] = nonce;
	s[15] = 0;
	for (int i = 0; i < 16; i++)
		x[i] = s[i];
	for (int i = 0; i < 80; i++) {
		const uint8_t *q = QUARTER[i & 7];
		u32 a = x[q[0]], b = x[q[1]], c = x[q[2]], d = x[q[3]];
		a += b; d ^= a; d = R32(d, 16);
		c += d; b ^= c; b = R32(b, 20);
		a += b; d ^= a; d = R32(d, 24);
		c += d; b ^= c; b = R32(b, 25);
		x[q[0]] = a;
		x[q[1]] = b;
		x[q[2]] = c;
		x[q[3]] = d;
	}
	for (int i = 0; i < 64; i++)
		out[i] = (uint8_t)((x[i / 4] + s[i / 4]) >> (8 * (i & 3)));
}

static void stream(uint8_t *p, unsigned n, const uint8_t key[32], u32 nonce)
{
	uint8_t k[64];

	for (unsigned i = 0; i < n; i++) {
		if (!(i & 63u))
			chacha(k, key, i / 64u + 1u, nonce);
		p[i] ^= k[i & 63u];
	}
}

/* numbers mod 2^130 - 5, 26 bits a word */
static void poly_split(u32 v[5], const uint8_t b[16])
{
	u32 t[4];

	words(t, b, 4);
	v[0] = t[0] & 0x3FFFFFFu;
	v[1] = (t[0] >> 26 | t[1] << 6) & 0x3FFFFFFu;
	v[2] = (t[1] >> 20 | t[2] << 12) & 0x3FFFFFFu;
	v[3] = (t[2] >> 14 | t[3] << 18) & 0x3FFFFFFu;
	v[4] = t[3] >> 8;
}

static void poly_add(u32 h[5], const u32 r[5], const uint8_t *p, unsigned n)
{
	while (n) {
		unsigned k = n < 16 ? n : 16;
		uint8_t b[16];
		u32 v[5];
		u64 d[5], c = 0;
		for (unsigned i = 0; i < 16; i++)       /* filled up with 0 */
			b[i] = i < k ? p[i] : 0;
		poly_split(v, b);
		v[4] += 1u << 24;
		for (int i = 0; i < 5; i++)
			h[i] += v[i];
		for (int i = 0; i < 5; i++) {
			d[i] = 0;
			for (int j = 0; j < 5; j++)
				d[i] += (u64)h[j] * (j <= i ? r[i - j] : 5u * r[5 + i - j]);
		}
		for (int i = 0; i < 5; i++) {
			c += d[i];
			h[i] = (u32)c & 0x3FFFFFFu;
			c >>= 26;
		}
		c = c * 5u + h[0];
		h[0] = (u32)c & 0x3FFFFFFu;
		h[1] += (u32)(c >> 26);
		p += k;
		n -= k;
	}
}

static void tag_of(uint8_t tag[16], const uint8_t key[32], u32 nonce, const uint8_t *ad, unsigned an, const uint8_t *p, unsigned n)
{
	uint8_t k[64], len[16];
	u32 r[5], h[5], g[5], t[4], c;
	u64 v = 0;

	chacha(k, key, 0, nonce);
	for (int i = 0; i < 16; i++) {
		len[i] = 0;
		if ((i & 3) == 3)
			k[i] &= 15;
		else if (!(i & 3) && i)
			k[i] &= 252;
	}
	poly_split(r, k);
	for (int i = 0; i < 5; i++)
		h[i] = 0;
	poly_add(h, r, ad, an);
	poly_add(h, r, p, n);
	for (int i = 0; i < 2; i++) {
		len[i] = (uint8_t)(an >> (8 * i));
		len[8 + i] = (uint8_t)(n >> (8 * i));
	}
	poly_add(h, r, len, 16);
	for (int round = 0; round < 2; round++) {   /* all below 2^26 */
		c = 0;
		for (int i = 0; i < 5; i++) {
			h[i] += c;
			c = h[i] >> 26;
			h[i] &= 0x3FFFFFFu;
		}
		h[0] += 5u * c;
	}
	c = 5;                                      /* h + 5 - 2^130, taken if it is not below 0 */
	for (int i = 0; i < 5; i++) {
		g[i] = h[i] + c;
		c = g[i] >> 26;
		g[i] &= 0x3FFFFFFu;
	}
	c = 0u - c;
	for (int i = 0; i < 5; i++)
		h[i] = (h[i] & ~c) | (g[i] & c);
	t[0] = h[0] | h[1] << 26;
	t[1] = h[1] >> 6 | h[2] << 20;
	t[2] = h[2] >> 12 | h[3] << 14;
	t[3] = h[3] >> 18 | h[4] << 8;
	words(g, k + 16, 4);
	for (int i = 0; i < 4; i++) {
		v += (u64)t[i] + g[i];
		for (int j = 0; j < 4; j++)
			tag[4 * i + j] = (uint8_t)((u32)v >> (8 * j));
		v >>= 32;
	}
}

void CRYPT_Seal(const uint8_t key[32], uint32_t nonce, const uint8_t *ad, unsigned an, uint8_t *p, unsigned n)
{
	stream(p, n, key, nonce);
	tag_of(p + n, key, nonce, ad, an, p, n);
}

bool CRYPT_Open(const uint8_t key[32], uint32_t nonce, const uint8_t *ad, unsigned an, uint8_t *p, unsigned n)
{
	uint8_t tag[16];
	int d = 0;

	tag_of(tag, key, nonce, ad, an, p, n);
	for (unsigned i = 0; i < 16; i++)
		d |= tag[i] ^ p[n + i];
	if (!d)
		stream(p, n, key, nonce);
	return !d;
}
