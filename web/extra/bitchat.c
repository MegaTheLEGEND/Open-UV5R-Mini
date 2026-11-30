// BITCHAT: the public chat of the Bitchat phone app over Bluetooth LE, with one phone in range. Research, not tried on a radio.
//
// The protocol is the one of permissionlesstech/bitchat (public domain, Unlicense), worked out from its source; the code here is
// ours. The radio is the Bluetooth peripheral: it advertises the Bitchat service and the phone connects. Its name and messages
// are signed with Ed25519, with keys made new each time the app opens. Nothing is stored. Others' signatures are checked.
// No private messages (the Noise part), groups or pictures, and nothing is passed on to a second phone: the radio has one link.
#include "app/userapp.h"
#include "app/monitor.h"
#include "app/scratch.h"
#include "bt/bt.h"
#include "platform/jl_sdk/bt_le.h"
#include "store/name.h"

#define APP_VERSION "1.1"
#define APP_NEEDS   "NAME_Set"        // the system function that tells whether the system is new enough

typedef uint32_t u32;
typedef uint64_t u64;
typedef u32 Fe[8];                    // a number mod 2^255 - 19, least significant first, below 2^256
typedef struct { Fe x, y, z, t; } Ge;

#define TYPED    60                   // characters in a message of ours. A payload of 100 bytes may be compressed by the phone
                                      // before it checks our signature, which would then not fit: ours stay below
#define NICK     ((int)NAME_LEN)
#define SAY      160                  // of others', shown
#define MSGS     14
#define PEERS    10
#define PKT      1280                 // a packet with its padding
#define MTU      517
#define RING     4096u
#define TXQ      2048
#define ANN_MS   30000u

enum { T_ANNOUNCE = 1, T_MESSAGE = 2, T_LEAVE = 3 };
enum { F_TO = 1, F_SIGNED = 2, F_PACKED = 4, F_ROUTE = 8, F_RSR = 16 };

typedef struct { uint8_t id[8], key[32]; char nick[NICK + 1]; } Peer_t;
typedef struct { char who[NICK + 1]; bool own; char text[SAY + 1]; } Msg_t;

typedef struct {
	// from the controller: each ACL packet as its length, 1 if it starts a frame, its bytes
	volatile uint16_t ring_w, ring_r;
	volatile bool lost;
	uint8_t  ring[RING];
	uint8_t  l2[MTU + 8];             // the L2CAP frame coming in
	uint16_t l2_n;
	uint8_t  txq[TXQ];                // L2CAP frames going out, one after another
	uint16_t tx_n, tx_at, tx_left;    // tx_left: of the frame that has started
	uint8_t  in[PKT];                 // the Bitchat packet coming in
	uint16_t in_n;
	u32      in_ms;
	uint8_t  out[PKT];
	uint8_t  plain[1024];             // unpacked
	// the hash
	u64      h[8], w[16];
	uint8_t  blk[128];
	uint16_t blk_n;
	u32      blk_all;
	// the curve
	Fe       ta, tb, tc, td, te, tf, tg, th;
	Ge       p, q, sum;
	// unpacking
	uint16_t count[2][16], symbol[2][288];
	uint8_t  lengths[320];
	uint16_t offs[16];
	// ours
	uint8_t  seed[64], secret[64], pub[32], noise[32], id[8];
	// chat
	Peer_t   peer[PEERS];
	Msg_t    msg[MSGS];               // newest first
	u64      seen[24];
	char     edit[TYPED + 1];
} Work_t;
_Static_assert(sizeof(Work_t) <= SCRATCH_LEN, "too much RAM");

enum { V_CHAT, V_WRITE, V_NICK, V_PEERS };
static Work_t     *W;
static TextEntry_t s_te;
static uint8_t     s_view, s_peers, s_msgs, s_seen, s_scroll;
static bool        s_dirty, s_full, s_link, s_sub, s_clock, s_remote, s_exec;
static uint16_t    s_mtu, s_bad;
static u32         s_conns, s_ann;
static u64         s_last;
static u64         s_time;                    // the phone's clock, ms since 1970, at s_time_at
static u32         s_time_at;
static const char *s_note;

// ------------------------------------------------------------------ SHA-512, SHA-256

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
	u64 s[8], *w = W->w;

	for (int i = 0; i < 16; i++) {
		w[i] = 0;
		for (int j = 0; j < 8; j++)
			w[i] = w[i] << 8 | W->blk[8 * i + j];
	}
	for (int i = 0; i < 8; i++)
		s[i] = W->h[i];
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
		W->h[i] += s[i];
}

static void sha_start(void)
{
	for (int i = 0; i < 8; i++)
		W->h[i] = H512[i];
	W->blk_n = 0;
	W->blk_all = 0;
}

static void sha_add(const uint8_t *p, unsigned n)
{
	W->blk_all += n;
	while (n--) {
		W->blk[W->blk_n++] = *p++;
		if (W->blk_n == 128) {
			sha_block();
			W->blk_n = 0;
		}
	}
}

static void sha_end(uint8_t out[64])
{
	static const uint8_t first = 0x80, none = 0;
	u32 bits = W->blk_all * 8u;

	sha_add(&first, 1);
	while (W->blk_n != 112)
		sha_add(&none, 1);
	for (int i = 112; i < 124; i++)
		W->blk[i] = 0;
	for (int i = 0; i < 4; i++)
		W->blk[124 + i] = (uint8_t)(bits >> (24 - 8 * i));
	sha_block();
	for (int i = 0; i < 64; i++)
		out[i] = (uint8_t)(W->h[i / 8] >> (56 - 8 * (i & 7)));
}

// SHA-256 of 32 bytes: its constants are the top halves of SHA-512's
static void sha256_32(const uint8_t in[32], uint8_t out[32])
{
	u32 s[8], w[16];
#define R32(x, n) ((x) >> (n) | (x) << (32 - (n)))
	for (int i = 0; i < 16; i++)
		w[i] = i < 8 ? (u32)in[4 * i] << 24 | (u32)in[4 * i + 1] << 16 | (u32)in[4 * i + 2] << 8 | in[4 * i + 3] : i == 8 ? 0x80000000u : i == 15 ? 256u : 0u;
	for (int i = 0; i < 8; i++)
		s[i] = (u32)(H512[i] >> 32);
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
		s[i] += (u32)(H512[i] >> 32);
	for (int i = 0; i < 32; i++)
		out[i] = (uint8_t)(s[i / 4] >> (24 - 8 * (i & 3)));
}

// ------------------------------------------------------------------ numbers mod 2^255 - 19 (2^256 is 38)

static const Fe F0 = { 0 }, F1 = { 1 };
static const Fe FD  = { 0x135978A3, 0x75EB4DCA, 0x4141D8AB, 0x00700A4D, 0x7779E898, 0x8CC74079, 0x2B6FFE73, 0x52036CEE };
static const Fe FD2 = { 0x26B2F159, 0xEBD69B94, 0x8283B156, 0x00E0149A, 0xEEF3D130, 0x198E80F2, 0x56DFFCE7, 0x2406D9DC };
static const Fe FI  = { 0x4A0EA0B0, 0xC4EE1B27, 0xAD2FE478, 0x2F431806, 0x3DFBD7A7, 0x2B4D0099, 0x4FC1DF0B, 0x2B832480 };         // the square root of -1
static const Ge GB  = {
	{ 0x8F25D51A, 0xC9562D60, 0x9525A7B2, 0x692CC760, 0xFDD6DC5C, 0xC0A4E231, 0xCD6E53FE, 0x216936D3 },
	{ 0x66666658, 0x66666666, 0x66666666, 0x66666666, 0x66666666, 0x66666666, 0x66666666, 0x66666666 },
	{ 1 },
	{ 0xA5B7DDA3, 0x6DDE8AB3, 0x775152F5, 0x20F09F80, 0x64ABE37D, 0x66EA4E8E, 0xD78B7665, 0x67875F0F },
};
static const Fe ORDER = { 0x5CF5D3ED, 0x5812631A, 0xA2F79CD6, 0x14DEF9DE, 0x00000000, 0x00000000, 0x00000000, 0x10000000 };

static void f_copy(Fe r, const Fe a) { memcpy(r, a, 32); }

static void f_fold(Fe r, u32 c)                // r + c * 2^256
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
	while (borrow) {                            // 2^256 too much: 38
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
	for (int n = 0; n < 2; n++) {               // below 2^255 (+ a little), then below 2^255
		u64 v = (u64)(r[7] >> 31) * 19u;
		r[7] &= 0x7FFFFFFFu;
		for (int i = 0; i < 8; i++) {
			v += r[i];
			r[i] = (u32)v;
			v >>= 32;
		}
	}
	u64 v = 19;                                 // p or more: r + 19 has bit 255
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

// a to the power of 2^n - 1 with some bits out: p - 2 (the inverse; n 254, bits 2 and 4) or 2^252 - 3 (n 251, bit 1)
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

// ------------------------------------------------------------------ the curve and Ed25519

static __attribute__((noinline)) void g_add(Ge *p, const Ge *q)  // also p + p
{
	f_sub(W->ta, p->y, p->x);
	f_sub(W->tb, q->y, q->x);
	f_mul(W->ta, W->ta, W->tb);
	f_add(W->tb, p->y, p->x);
	f_add(W->tc, q->y, q->x);
	f_mul(W->tb, W->tb, W->tc);
	f_mul(W->tc, p->t, q->t);
	f_mul(W->tc, W->tc, FD2);
	f_mul(W->td, p->z, q->z);
	f_add(W->td, W->td, W->td);
	f_sub(W->te, W->tb, W->ta);
	f_sub(W->tf, W->td, W->tc);
	f_add(W->tg, W->td, W->tc);
	f_add(W->th, W->tb, W->ta);
	f_mul(p->x, W->te, W->tf);
	f_mul(p->y, W->th, W->tg);
	f_mul(p->z, W->tg, W->tf);
	f_mul(p->t, W->te, W->th);
}

// W->sum = [a] B + [b] W->q (b may be 0: none)
static void g_mul(const uint8_t a[32], const uint8_t *b)
{
	BT_LeReport_t none;

	memset(&W->sum, 0, sizeof W->sum);
	W->sum.y[0] = W->sum.z[0] = 1;
	for (int i = 255; i >= 0; i--) {
		g_add(&W->sum, &W->sum);
		if (a[i / 8] >> (i & 7) & 1)
			g_add(&W->sum, &GB);
		if (b && b[i / 8] >> (i & 7) & 1)
			g_add(&W->sum, &W->q);
		if (!(i & 15)) {                        // it takes a while: the Bluetooth link goes on meanwhile
			SYSTEM_WatchdogClear();
			(void)BT_LePoll(&none);
		}
	}
}

static void g_pack(uint8_t out[32], const Ge *p)
{
	uint8_t x[32];

	f_pow(W->ta, p->z, 253, 2, 4);
	f_mul(W->tb, p->x, W->ta);
	f_mul(W->tc, p->y, W->ta);
	f_pack(x, W->tb);
	f_pack(out, W->tc);
	out[31] ^= (uint8_t)((x[0] & 1u) << 7);
}

// W->q = minus the point in[]; false: it is none
static bool g_unpack_neg(const uint8_t in[32])
{
	Ge *r = &W->q;

	for (int i = 0; i < 8; i++)
		r->y[i] = (u32)in[4 * i] | (u32)in[4 * i + 1] << 8 | (u32)in[4 * i + 2] << 16 | (u32)in[4 * i + 3] << 24;
	r->y[7] &= 0x7FFFFFFFu;
	f_copy(r->z, F1);
	f_mul(W->ta, r->y, r->y);                   // x2 = (y2 - 1) / (d y2 + 1)
	f_mul(W->tb, W->ta, FD);
	f_sub(W->ta, W->ta, F1);                    // ta: above, tb: below
	f_add(W->tb, W->tb, F1);
	f_mul(W->tc, W->tb, W->tb);                 // tb^2
	f_mul(W->td, W->tc, W->tb);                 // tb^3
	f_mul(W->te, W->tc, W->td);                 // tb^5
	f_mul(W->te, W->te, W->tc);                 // tb^7
	f_mul(W->te, W->te, W->ta);
	f_pow(W->te, W->te, 250, 1, 1);
	f_mul(W->te, W->te, W->ta);
	f_mul(r->x, W->te, W->td);                  // ta tb^3 (ta tb^7)^(2^252 - 3)
	f_mul(W->tc, r->x, r->x);
	f_mul(W->tc, W->tc, W->tb);
	if (!f_same(W->tc, W->ta))
		f_mul(r->x, r->x, FI);
	f_mul(W->tc, r->x, r->x);
	f_mul(W->tc, W->tc, W->tb);
	if (!f_same(W->tc, W->ta))
		return false;
	uint8_t b[32];
	f_pack(b, r->x);
	if ((b[0] & 1u) == in[31] >> 7)
		f_sub(r->x, F0, r->x);
	f_mul(r->t, r->x, r->y);
	return true;
}

static bool scalar_small(const u32 s[8])       // below the order
{
	for (int i = 7; i >= 0; i--)
		if (s[i] != ORDER[i])
			return s[i] < ORDER[i];
	return false;
}

// the remainder of 512 bits, a bit at a time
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

static void hash_mod(uint8_t out[32])          // the hash's end, mod the order
{
	uint8_t h[64];
	u32 x[16];

	sha_end(h);
	words(x, h, 16);
	scalar_mod(out, x);
}

static void ed_key(void)                       // pub and secret from seed
{
	sha_start();
	sha_add(W->seed, 32);
	sha_end(W->secret);
	W->secret[0] &= 248u;
	W->secret[31] = (uint8_t)((W->secret[31] & 63u) | 64u);
	g_mul(W->secret, 0);
	g_pack(W->pub, &W->sum);
}

static void ed_sign(const uint8_t *m, unsigned n, uint8_t sig[64])
{
	uint8_t r[32], k[32];
	u32 a[8], b[8], t[16];
	u64 v = 0;

	sha_start();
	sha_add(W->secret + 32, 32);
	sha_add(m, n);
	hash_mod(r);
	g_mul(r, 0);
	g_pack(sig, &W->sum);
	sha_start();
	sha_add(sig, 32);
	sha_add(W->pub, 32);
	sha_add(m, n);
	hash_mod(k);
	words(a, k, 8);
	words(b, W->secret, 8);
	mul8(t, a, b);
	words(a, r, 8);
	for (int i = 0; i < 16; i++) {
		v += (u64)t[i] + (i < 8 ? a[i] : 0u);
		t[i] = (u32)v;
		v >>= 32;
	}
	scalar_mod(sig + 32, t);
}

static bool ed_check(const uint8_t *m, unsigned n, const uint8_t sig[64], const uint8_t key[32])
{
	uint8_t k[32], r[32];
	u32 s[8];
	int d = 0;

	words(s, sig + 32, 8);
	if (!scalar_small(s) || !g_unpack_neg(key))
		return false;
	sha_start();
	sha_add(sig, 32);
	sha_add(key, 32);
	sha_add(m, n);
	hash_mod(k);
	g_mul(sig + 32, k);
	g_pack(r, &W->sum);
	for (int i = 0; i < 32; i++)
		d |= r[i] ^ sig[i];
	return !d;
}

// ------------------------------------------------------------------ unpacking (deflate)

typedef struct { const uint8_t *p; unsigned n, at, bit; uint8_t *out; unsigned len, max; bool bad; } Inf_t;

static unsigned bits(Inf_t *f, unsigned n)
{
	unsigned v = 0;

	for (unsigned i = 0; i < n; i++) {
		if (f->at >= f->n) {
			f->bad = true;
			return 0;
		}
		v |= (unsigned)(f->p[f->at] >> f->bit & 1) << i;
		if (++f->bit == 8) {
			f->bit = 0;
			f->at++;
		}
	}
	return v;
}

static void codes(int t, const uint8_t *len, unsigned n)
{
	uint16_t *c = W->count[t];

	for (int i = 0; i < 16; i++)
		c[i] = 0;
	for (unsigned i = 0; i < n; i++)
		c[len[i]]++;
	c[0] = 0;
	W->offs[1] = 0;
	for (int i = 1; i < 15; i++)
		W->offs[i + 1] = (uint16_t)(W->offs[i] + c[i]);
	for (unsigned i = 0; i < n; i++)
		if (len[i])
			W->symbol[t][W->offs[len[i]]++] = (uint16_t)i;
}

static unsigned code(Inf_t *f, int t)
{
	int c = 0, first = 0, at = 0;

	for (int i = 1; i < 16; i++) {
		int n = W->count[t][i];
		c |= (int)bits(f, 1);
		if (c - n < first)
			return W->symbol[t][at + (c - first)];
		at += n;
		first = (first + n) << 1;
		c <<= 1;
		if (f->bad)
			return 256;
	}
	f->bad = true;
	return 256;
}

static void give(Inf_t *f, uint8_t b)
{
	if (f->len >= f->max)
		f->bad = true;
	else
		f->out[f->len++] = b;
}

static void block(Inf_t *f)
{
	static const uint16_t LB[] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
	for (;;) {
		unsigned s = code(f, 0);
		if (f->bad || s == 256)
			return;
		if (s < 256) {
			give(f, (uint8_t)s);
			continue;
		}
		s -= 257;
		if (s > 28) {
			f->bad = true;
			return;
		}
		unsigned n = LB[s] + (s < 8 || s == 28 ? 0 : bits(f, (s - 4) / 4)), d = code(f, 1);
		if (d > 29) {
			f->bad = true;
			return;
		}
		d = d < 4 ? d + 1 : (((2u + (d & 1u)) << ((d - 2) / 2)) + 1u + bits(f, (d - 2) / 2));
		if (d > f->len) {
			f->bad = true;
			return;
		}
		while (n-- && !f->bad)
			give(f, f->out[f->len - d]);
	}
}

// what p packs into W->plain: its length, -1: it can't be
static int inflate(const uint8_t *p, unsigned n)
{
	static const uint8_t ORD[] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
	Inf_t f = { p, n, 0, 0, W->plain, 0, sizeof W->plain, false };
	bool last;

	if (n > 2 && (p[0] & 15) == 8 && !((p[0] << 8 | p[1]) % 31))
		f.at = 2;                               // with zlib's two bytes in front
	do {
		last = bits(&f, 1);
		unsigned kind = bits(&f, 2);
		uint8_t *l = W->lengths;
		if (kind == 0) {
			if (f.bit) {
				f.bit = 0;
				f.at++;
			}
			unsigned k = bits(&f, 16);
			(void)bits(&f, 16);
			while (k-- && !f.bad)
				give(&f, (uint8_t)bits(&f, 8));
		} else if (kind == 1) {
			for (int i = 0; i < 288; i++)
				l[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
			codes(0, l, 288);
			for (int i = 0; i < 30; i++)
				l[i] = 5;
			codes(1, l, 30);
			block(&f);
		} else if (kind == 2) {
			unsigned nl = bits(&f, 5) + 257, nd = bits(&f, 5) + 1, nc = bits(&f, 4) + 4, i;
			for (i = 0; i < 19; i++)
				l[ORD[i]] = i < nc ? (uint8_t)bits(&f, 3) : 0;
			codes(0, l, 19);
			for (i = 0; i < nl + nd && !f.bad; ) {
				unsigned s = code(&f, 0), k = 1;
				uint8_t v = (uint8_t)s;
				if (s > 15) {
					v = s == 16 && i ? l[i - 1] : 0;
					k = s == 16 ? 3 + bits(&f, 2) : s == 17 ? 3 + bits(&f, 3) : 11 + bits(&f, 7);
				}
				while (k-- && i < nl + nd)
					l[i++] = v;
			}
			codes(0, l, nl);
			codes(1, l + nl, nd);
			block(&f);
		} else
			f.bad = true;
	} while (!last && !f.bad);
	return f.bad ? -1 : (int)f.len;
}

// ------------------------------------------------------------------ Bluetooth: L2CAP and the GATT server

// connectable advertising: flags and the service's UUID, F47B5E2D-4A9E-4C5A-9B3F-8E1D2C3A4B5C
static const uint8_t ADV[] = { 2, 0x01, 0x06, 17, 0x07, 0x5C, 0x4B, 0x3A, 0x2C, 0x1D, 0x8E, 0x3F, 0x9B, 0x5A, 0x4C, 0x9E, 0x4A, 0x2D, 0x5E, 0x7B, 0xF4 };
#define SERVICE (ADV + 5)
// the characteristic, A1B2C3D4-E5F6-4A5B-8C9D-0E1F2A3B4C5D: anything, to write and to be told about
static const uint8_t CHAR[] = { 0x1C, 6, 0, 0x5D, 0x4C, 0x3B, 0x2A, 0x1F, 0x0E, 0x9D, 0x8C, 0x5B, 0x4A, 0xF6, 0xE5, 0xD4, 0xC3, 0xB2, 0xA1 };
static const uint8_t GAP[] = { 0x00, 0x18 }, NAME_CH[] = { 0x02, 3, 0, 0x00, 0x2A };
#define H_VALUE 6
#define H_CCCD  7
static const struct { uint16_t type; uint8_t len; const uint8_t *data; } DB[] = {      // handles 1 and up
	{ 0x2800, 2, GAP }, { 0x2803, 5, NAME_CH }, { 0x2A00, 0, (const uint8_t *)gRadioName },
	{ 0x2800, 16, SERVICE }, { 0x2803, 19, CHAR }, { 0, 0, 0 }, { 0x2902, 0, 0 },
};
#define ROWS ((int)(sizeof DB / sizeof DB[0]))
static unsigned len_of(int h)                 // of handle h's value; the radio's name is as long as it is
{
	unsigned n = DB[h - 1].len;

	if (DB[h - 1].type == 0x2A00)
		while (gRadioName[n])
			n++;
	return n;
}

static bool acl(const uint8_t *p, uint16_t size)                // inside the controller: keep it
{
	uint16_t w = W->ring_w, n = size < 4 ? 0 : (uint16_t)(p[2] | p[3] << 8);

	if (n > size - 4 || n > 255)
		return true;
	if ((uint16_t)(w - W->ring_r) + n + 2u > RING) {
		W->lost = true;
		return true;
	}
	W->ring[w++ & (RING - 1u)] = (uint8_t)n;
	W->ring[w++ & (RING - 1u)] = (p[1] & 0x30u) != 0x10u;
	for (unsigned i = 0; i < n; i++)
		W->ring[w++ & (RING - 1u)] = p[4 + i];
	W->ring_w = w;
	return true;
}

static uint8_t *frame(uint16_t cid, unsigned n)                 // room for one to go out; 0: none
{
	uint8_t *f;

	if (W->tx_at == W->tx_n && !W->tx_left)
		W->tx_at = W->tx_n = 0;
	if (W->tx_n + n + 4u > TXQ)
		return 0;
	f = W->txq + W->tx_n;
	f[0] = (uint8_t)n;
	f[1] = (uint8_t)(n >> 8);
	f[2] = (uint8_t)cid;
	f[3] = 0;
	W->tx_n = (uint16_t)(W->tx_n + n + 4u);
	return f + 4;
}

static void pump(void)
{
	while (W->tx_at < W->tx_n) {
		const uint8_t *f = W->txq + W->tx_at;
		bool first = !W->tx_left;
		uint16_t left = first ? (uint16_t)(4 + (f[0] | f[1] << 8)) : W->tx_left, n = left > 27 ? 27 : left;
		int r = BT_AclSend(f, n, first);
		if (r <= 0)
			return;
		W->tx_at = (uint16_t)(W->tx_at + n);
		W->tx_left = (uint16_t)(left - n);
	}
}

static void answer(const uint8_t *p, unsigned n)
{
	uint8_t *f = frame(4, n);

	if (f)
		memcpy(f, p, n);
}

static void refuse(uint8_t op, uint16_t h, uint8_t why)
{
	uint8_t e[5] = { 1, op, (uint8_t)h, (uint8_t)(h >> 8), why };
	answer(e, 5);
}

static void packet(void);
static int whole(const uint8_t *p, unsigned n);

// bytes written to the characteristic: packets, whole or in pieces
static void written(const uint8_t *p, unsigned n)
{
	int want;

	if (W->in_n && gAppsUptimeMs - W->in_ms > 4000u)
		W->in_n = 0;
	if (W->in_n + n > PKT) {
		W->in_n = 0;
		return;
	}
	memcpy(W->in + W->in_n, p, n);
	W->in_n = (uint16_t)(W->in_n + n);
	W->in_ms = gAppsUptimeMs;
	want = whole(W->in, W->in_n);
	if (want < 0) {
		W->in_n = 0;
		s_bad++;
	} else if (want && W->in_n >= want) {
		W->in_n = (uint16_t)want;               // what follows is padding
		packet();
		W->in_n = 0;
	}
}

static void att(const uint8_t *p, unsigned n)
{
	uint8_t o[26], op = p[0];
	uint16_t a = n >= 3 ? (uint16_t)(p[1] | p[2] << 8) : 0, b = n >= 5 ? (uint16_t)(p[3] | p[4] << 8) : 0;
	unsigned k = 0;

	if (op == 0x02 && n >= 3) {                 // MTU
		s_mtu = a < 23 ? 23 : a > MTU ? MTU : a;
		o[0] = 3;
		o[1] = (uint8_t)MTU;
		o[2] = MTU >> 8;
		answer(o, 3);
	} else if (op == 0x04 && n >= 5) {          // the types of handles a to b: of one kind of UUID
		for (int h = a ? a : 1; h <= b && h <= ROWS && k + 18 <= 22; h++) {
			bool is = h == H_VALUE;
			if (k && is != (o[1] == 2))
				break;
			o[0] = 5;
			o[1] = is ? 2 : 1;
			o[2 + k++] = (uint8_t)h;
			o[2 + k++] = 0;
			if (is) {
				memcpy(o + 2 + k, CHAR + 3, 16);
				k += 16;
				break;
			}
			o[2 + k++] = (uint8_t)DB[h - 1].type;
			o[2 + k++] = (uint8_t)(DB[h - 1].type >> 8);
			if (k >= 20)
				break;
		}
		if (k)
			answer(o, 2 + k);
		else
			refuse(op, a, 0x0A);
	} else if ((op == 0x10 || op == 0x08) && n >= 7) {   // services or characteristics (or a value by its type)
		uint16_t type = (uint16_t)(p[5] | p[6] << 8);
		int h = a ? a : 1;
		if (n == 7)
			for (; h <= b && h <= ROWS; h++)
				if (DB[h - 1].type == type)
					break;
		if (n != 7 || h > b || h > ROWS || (op == 0x10 && type != 0x2800))
			refuse(op, a, 0x0A);
		else {
			unsigned len = len_of(h);
			o[0] = op + 1;
			o[2] = (uint8_t)h;
			o[3] = 0;
			if (op == 0x10) {
				o[4] = h == 1 ? 3 : ROWS;
				o[5] = 0;
				k = 2;
			}
			if (len > 22u - 4u - k)                 // the 128 bit characteristic is 21: it fits
				len = DB[h - 1].type == 0x2803 ? len : 22u - 4u - k;
			o[1] = (uint8_t)(2 + k + len);
			if (DB[h - 1].data)
				memcpy(o + 4 + k, DB[h - 1].data, len);
			answer(o, 4 + k + len);
		}
	} else if (op == 0x06 && n >= 7) {          // the service with this UUID
		unsigned len = n - 7;
		int h = a ? a : 1;
		for (; h <= b && h <= ROWS; h++) {
			unsigned i = 0;
			if (DB[h - 1].type != 0x2800 || (p[5] | p[6] << 8) != 0x2800 || DB[h - 1].len != len)
				continue;
			while (i < len && p[7 + i] == DB[h - 1].data[i])
				i++;
			if (i == len)
				break;
		}
		if (h <= b && h <= ROWS) {
			o[0] = 7;
			o[1] = (uint8_t)h;
			o[2] = 0;
			o[3] = h == 1 ? 3 : ROWS;
			o[4] = 0;
			answer(o, 5);
		} else
			refuse(op, a, 0x0A);
	} else if ((op == 0x0A && n >= 3) || (op == 0x0C && n >= 5)) {  // read
		unsigned at = op == 0x0C ? b : 0;
		if (!a || a > ROWS)
			refuse(op, a, 0x01);
		else {
			unsigned len = a == H_CCCD ? 2 : len_of(a);
			o[0] = op + 1;
			o[1] = s_sub;
			o[2] = 0;
			if (a != H_CCCD && at < len)
				memcpy(o + 1, DB[a - 1].data + at, len - at);
			answer(o, 1 + (at < len ? len - at : 0));
		}
	} else if ((op == 0x12 || op == 0x52) && n >= 3) {   // write
		if (a == H_CCCD && n >= 4) {
			s_sub = p[3] & 1;
			s_ann = gAppsUptimeMs;
			s_dirty = true;
		} else if (a != H_VALUE) {
			if (op == 0x12)
				refuse(op, a, 0x03);
			return;
		}
		if (op == 0x12) {
			o[0] = 0x13;
			answer(o, 1);
		}
		if (a == H_VALUE)
			written(p + 3, n - 3);
	} else if (op == 0x16 && n >= 5) {          // a long write, in pieces
		if (a != H_VALUE || b + n - 5u > PKT) {
			refuse(op, a, a != H_VALUE ? 0x03 : 0x09);
			return;
		}
		if (!b && !s_exec)
			W->in_n = 0;
		s_exec = true;
		memcpy(W->in + b, p + 5, n - 5u);
		if (b + n - 5u > W->in_n)
			W->in_n = (uint16_t)(b + n - 5u);
		W->in_ms = gAppsUptimeMs;
		uint8_t *f = frame(4, n);
		if (f) {
			memcpy(f, p, n);
			f[0] = 0x17;
		}
	} else if (op == 0x18 && n >= 2) {
		o[0] = 0x19;
		answer(o, 1);
		if (s_exec && p[1] == 1)
			written(W->in, 0);                  // all there: see what it is
		else
			W->in_n = 0;
		s_exec = false;
	} else if (!(op & 0x40) && op != 0x1E)
		refuse(op, 0, 0x06);
}

static void l2cap(const uint8_t *p, unsigned n)
{
	uint16_t cid = (uint16_t)(p[2] | p[3] << 8);
	uint8_t *f;

	p += 4;
	if (!n)
		return;
	if (cid == 4)
		att(p, n);
	else if (cid == 6 && p[0] == 1 && (f = frame(6, 2)) != 0) {   // pairing isn't needed and isn't offered
		f[0] = 5;
		f[1] = 5;
	} else if (cid == 5 && n >= 4 && !(p[0] & 1) && p[0] != 0x0A && (f = frame(5, 6)) != 0) {  // a request we don't know
		f[0] = 1;
		f[1] = p[1];
		f[2] = 2;
		f[3] = f[4] = f[5] = 0;
	}
}

static void receive(void)
{
	while (W->ring_r != W->ring_w) {
		uint16_t r = W->ring_r;
		unsigned n = W->ring[r++ & (RING - 1u)];
		bool first = W->ring[r++ & (RING - 1u)];
		if (first)
			W->l2_n = 0;
		if ((!first && !W->l2_n) || W->l2_n + n > sizeof W->l2)   // of a frame that was dropped, or too long
			W->l2_n = 0;
		else
			for (unsigned i = 0; i < n; i++)
				W->l2[W->l2_n++] = W->ring[(r + i) & (RING - 1u)];
		W->ring_r = (uint16_t)(r + n);
		if (W->l2_n >= 4) {
			unsigned want = 4u + (unsigned)(W->l2[0] | W->l2[1] << 8);
			if (W->l2_n >= want) {
				W->l2_n = 0;
				l2cap(W->l2, want - 4u);
				pump();
			}
		}
	}
	if (W->lost) {
		W->lost = false;
		W->l2_n = 0;
		s_bad++;
	}
}

// ------------------------------------------------------------------ Bitchat packets

static unsigned header(const uint8_t *p) { return p[0] == 2 ? 24u : 22u; }   // with the sender

// a packet's length from its first n bytes, 0: not known yet, -1: none of ours
static int whole(const uint8_t *p, unsigned n)
{
	u32 len, add;

	if (n && p[0] != 1 && p[0] != 2)
		return -1;
	if (n < 22 || n < header(p))
		return 0;
	len = p[0] == 2 ? (u32)p[12] << 24 | (u32)p[13] << 16 | (u32)p[14] << 8 | p[15] : (u32)p[12] << 8 | p[13];
	add = header(p) + (p[11] & F_TO ? 8 : 0) + (p[11] & F_SIGNED ? 64 : 0);
	if (p[0] == 2 && p[11] & F_ROUTE) {
		unsigned at = header(p) + (p[11] & F_TO ? 8 : 0);
		if (n <= at)
			return 0;
		add += 1u + 8u * p[at];
	}
	return len > PKT - 256u || len + add > PKT - 256u ? -1 : (int)(len + add);
}

static u64 stamp(const uint8_t *p)
{
	u64 v = 0;

	for (int i = 0; i < 8; i++)
		v = v << 8 | p[3 + i];
	return v;
}

static u64 now(void) { return s_time + (gAppsUptimeMs - s_time_at); }

// what is signed: the packet without its signature, the ttl 0, padded to the next 256 bytes
static unsigned to_sign(uint8_t *p, unsigned n)
{
	unsigned to = (n + 255u) / 256u * 256u;

	p[2] = 0;
	p[11] &= (uint8_t)~(F_SIGNED | F_RSR);
	memset(p + n, (int)(to - n), to - n);
	return to;
}

static bool same(const uint8_t *a, const uint8_t *b, unsigned n)
{
	while (n && *a == *b) {
		a++;
		b++;
		n--;
	}
	return !n;
}

static Peer_t *find(const uint8_t *id)
{
	for (int i = 0; i < s_peers; i++)
		if (same(W->peer[i].id, id, 8))
			return &W->peer[i];
	return 0;
}

static void text_of(char *to, const uint8_t *p, unsigned n, unsigned max)
{
	unsigned k = 0;

	for (unsigned i = 0; i < n && k < max; i++)
		if (p[i] < 0x80u)
			to[k++] = p[i] < ' ' ? ' ' : (char)p[i];
		else if (p[i] >= 0xC0u)                 // a letter the radio doesn't have
			to[k++] = '?';
	to[k] = 0;
}

static Msg_t *add(const char *who)
{
	for (int i = MSGS - 1; i; i--)
		W->msg[i] = W->msg[i - 1];
	if (s_msgs < MSGS)
		s_msgs++;
	Put(W->msg[0].who, who);
	W->msg[0].own = false;
	W->msg[0].text[0] = 0;
	s_scroll = 0;
	s_dirty = true;
	return &W->msg[0];
}

static void announced(const uint8_t *p, unsigned n, const uint8_t *id, u64 at, uint8_t *pkt, unsigned len, const uint8_t *sig)
{
	const uint8_t *nick = 0, *noise = 0, *key = 0;
	unsigned nick_n = 0;
	uint8_t h[32];
	Peer_t *e;

	for (unsigned i = 0; i + 2 <= n; i += 2u + p[i + 1]) {
		if (i + 2u + p[i + 1] > n)
			return;
		if (p[i] == 1) {
			nick = p + i + 2;
			nick_n = p[i + 1];
		} else if (p[i] == 2 && p[i + 1] == 32)
			noise = p + i + 2;
		else if (p[i] == 3 && p[i + 1] == 32)
			key = p + i + 2;
	}
	if (!nick || !noise || !key || !sig)
		return;
	sha256_32(noise, h);
	e = find(id);
	if (!same(h, id, 8) || (e && !same(e->key, key, 32)) || !ed_check(pkt, to_sign(pkt, len), sig, key)) {
		s_bad++;
		return;
	}
	if (!s_clock || at > now()) {               // the radio has no clock: theirs
		s_time = at;
		s_time_at = gAppsUptimeMs;
		s_clock = true;
	}
	if (!e) {
		if (s_peers == PEERS) {                 // the one longest here goes
			for (int i = 1; i < PEERS; i++)
				W->peer[i - 1] = W->peer[i];
			s_peers--;
		}
		e = &W->peer[s_peers++];
		memcpy(e->id, id, 8);
		memcpy(e->key, key, 32);
		s_ann = gAppsUptimeMs;                  // say who we are
	}
	text_of(e->nick, nick, nick_n, NICK);
	s_dirty = true;
}

static void packet(void)
{
	uint8_t *p = W->in, *body = p + header(p), flags = p[11], type = p[1], id[8], sig[64];
	unsigned n, len = W->in_n - (flags & F_SIGNED ? 64u : 0u);
	u64 at = stamp(p), tag;
	Peer_t *e;

	memcpy(id, p + header(p) - 8, 8);
	if (same(id, W->id, 8) || (type != T_ANNOUNCE && type != T_MESSAGE && type != T_LEAVE))
		return;
	if (flags & F_TO) {                         // to everybody is eight times FF
		for (int i = 0; i < 8; i++)
			if (body[i] != 0xFF)
				return;
		body += 8;
	}
	if (p[0] == 2 && flags & F_ROUTE)
		body += 1u + 8u * body[0];
	if (body > p + len)
		return;
	n = (unsigned)(p + len - body);
	if (flags & F_SIGNED)
		memcpy(sig, p + len, 64);
	tag = at ^ (u64)type << 56;
	for (int i = 0; i < 4; i++)
		tag ^= (u64)id[i] << (8 * i + 16);
	for (unsigned i = 0; i < sizeof W->seen / sizeof W->seen[0]; i++)
		if (W->seen[i] == tag)
			return;
	if (flags & F_PACKED) {
		int k, skip = p[0] == 2 ? 4 : 2;
		k = n > (unsigned)skip ? inflate(body + skip, n - (unsigned)skip) : -1;
		if (k < 0) {
			s_bad++;
			return;
		}
		body = W->plain;
		n = (unsigned)k;
	}
	// the signature is over the bytes as they came, padded behind: the body stays where it is
	if (type == T_ANNOUNCE)
		announced(body, n, id, at, p, len, flags & F_SIGNED ? sig : 0);
	else {
		char who[NICK + 1];
		e = find(id);
		if (!e) {                               // passed on by the phone, its name not heard yet
			UI_FormatHex(who + 1, (u32)id[0] << 8 | id[1], 4);
			who[0] = '?';
		} else if (!(flags & F_SIGNED) || !ed_check(p, to_sign(p, len), sig, e->key)) {
			s_bad++;
			s_dirty = true;
			return;
		} else
			Put(who, e->nick);
		if (type == T_LEAVE) {
			if (e) {
				for (Peer_t *q = e; q + 1 < W->peer + s_peers; q++)
					*q = q[1];
				s_peers--;
				s_dirty = true;
			}
			return;
		}
		text_of(add(who)->text, body, n, SAY);
		RADIO_Beep(1200, 60);
	}
	W->seen[s_seen++ % (sizeof W->seen / sizeof W->seen[0])] = tag;
}

// a packet of ours: signed, then told to the phone, in as many pieces as it takes
static bool send(uint8_t type, const uint8_t *body, unsigned n)
{
	uint8_t *p = W->out, sig[64];
	unsigned len = 22u + n, size = len + 64u, piece = s_mtu - 3u;
	u64 t = now();

	if (!s_sub || !s_clock || W->tx_n - W->tx_at + size + 7u * (size / piece + 1u) > TXQ)
		return false;
	if (t <= s_last)                            // never the same time twice
		t = s_last + 1u;
	s_last = t;
	p[0] = 1;
	p[1] = type;
	for (int i = 0; i < 8; i++)
		p[3 + i] = (uint8_t)(t >> (56 - 8 * i));
	p[11] = 0;
	p[12] = (uint8_t)(n >> 8);
	p[13] = (uint8_t)n;
	memcpy(p + 14, W->id, 8);
	memcpy(p + 22, body, n);
	ed_sign(p, to_sign(p, len), sig);
	p[2] = 7;                                   // ttl
	p[11] = F_SIGNED;
	memcpy(p + len, sig, 64);
	for (unsigned i = 0; i < size; i += piece) {
		unsigned k = size - i < piece ? size - i : piece;
		uint8_t *f = frame(4, 3u + k);
		if (!f)
			return false;
		f[0] = 0x1B;
		f[1] = H_VALUE;
		f[2] = 0;
		memcpy(f + 3, p + i, k);
	}
	return true;
}

static void announce(void)
{
	uint8_t b[2 + NICK + 34 + 34];
	unsigned n = 0;

	while (gRadioName[n]) {
		b[2 + n] = (uint8_t)gRadioName[n];
		n++;
	}
	b[0] = 1;
	b[1] = (uint8_t)n;
	n += 2;
	b[n++] = 2;
	b[n++] = 32;
	memcpy(b + n, W->noise, 32);
	n += 32;
	b[n++] = 3;
	b[n++] = 32;
	memcpy(b + n, W->pub, 32);
	if (send(T_ANNOUNCE, b, n + 32))
		s_ann = gAppsUptimeMs + ANN_MS;
}

// ------------------------------------------------------------------ the app

static void got(const uint8_t *p, uint16_t n) { (void)p; (void)n; }

static void enter(void)
{
	u32 len;
	uint8_t *s = SCRATCH_Get(&len);

	W = (Work_t *)(void *)s;
	memset(W, 0, sizeof *W);
	s_full = s_dirty = true;
	s_view = V_CHAT;
	if (!(BT_Caps() & BT_CAP_LE_DATA)) {
		return;
	}
#if MON_ENABLE
	if (gMonBt) {                               // the link is the remote control's
		s_remote = true;
		return;
	}
#endif
	sha_start();                                // new keys, from the chip's random numbers
	for (int i = 0; i < 64; i++) {
		u32 v = (u32)Random(0x7FFFFFFF);
		sha_add((const uint8_t *)&v, 4);
		SYSTEM_DelayUs(40u + (v & 31u));
	}
	sha_end(W->seed);
	memcpy(W->noise, W->seed + 32, 32);
	memset(W->seed + 32, 0, 32);
	ed_key();
	sha256_32(W->noise, W->plain);
	memcpy(W->id, W->plain, 8);
	s_conns = gBtLe.conns;
	s_mtu = 23;
	gBtRaw.adv = ADV;
	gBtRaw.adv_len = sizeof ADV;
	gBtRaw.addr = 0x42;
	gBtRaw.acl = acl;
	BT_Init(got);
}

static void leave(void)
{
	TEXT_End();
	if (!s_remote) {
		BT_Init(0);
		gBtRaw.acl = 0;
		gBtRaw.adv = 0;
		gBtRaw.addr = 0;
	}
	if (W)                                      // the keys too
		memset(W, 0, sizeof *W);
}

static void say(void)
{
	Msg_t *m;
	unsigned n = 0;

	while (W->edit[n])
		n++;
	if (!n)
		return;
	if (!s_sub || !s_clock) {
		s_note = "NO PHONE CONNECTED";
		return;
	}
	s_note = send(T_MESSAGE, (const uint8_t *)W->edit, n) ? 0 : "BUSY, TRY AGAIN";
	if (s_note)
		return;
	m = add(gRadioName);
	m->own = true;
	Put(m->text, W->edit);
	W->edit[0] = 0;
}

static AppsResult_t key(KEY_Code_t k)
{
	s_dirty = true;
	if (s_view == V_WRITE || s_view == V_NICK) {
		TextResult_t r = TEXT_Key(&s_te, k, gAppsUptimeMs);
		if (r == TEXT_EDITING)
			return APPS_STAY;
		if (r == TEXT_DONE && s_view == V_WRITE)
			say();
		if (s_view == V_NICK) {
			if (r == TEXT_DONE)                 // the radio's, everywhere
				(void)NAME_Set(W->edit);
			W->edit[0] = 0;
			s_ann = gAppsUptimeMs;
		}
		s_view = V_CHAT;
		s_full = true;
		return APPS_STAY;
	}
	if (k == KEY_ACT_EXIT) {
		if (s_view == V_CHAT)
			return APPS_EXIT;
		s_view = V_CHAT;
		s_full = true;
		return APPS_STAY;
	}
	if (s_view != V_CHAT || gBtRaw.acl != acl)
		return APPS_STAY;
	s_note = 0;
	if (k == KEY_1 || k == KEY_ACT_MENU) {
		s_view = V_WRITE;
		TEXT_Start(&s_te, W->edit, TYPED, TEXT_FREE);
	} else if (k == KEY_2)
		s_view = V_PEERS;
	else if (k == KEY_3) {
		s_view = V_NICK;
		Put(W->edit, gRadioName);
		TEXT_Start(&s_te, W->edit, NICK, TEXT_NAME);
	} else if (k == KEY_0)
		s_msgs = s_scroll = 0;
	else if (k == KEY_ACT_UP && s_scroll < 60)
		s_scroll++;
	else if (k == KEY_ACT_DOWN && s_scroll)
		s_scroll--;
	s_full = s_view != V_CHAT;
	return APPS_STAY;
}

#define COLS 21
static unsigned long_of(const char *s)
{
	unsigned n = 0;

	while (s[n])
		n++;
	return n;
}

static void draw_chat(void)
{
	char b[COLS + 1], *o;
	int row = 8, skip = s_scroll;

	for (int m = 0; m < s_msgs && row >= 0; m++) {
		const Msg_t *e = &W->msg[m];
		unsigned w = long_of(e->who), all = w + 2u + long_of(e->text), lines = (all + COLS - 1u) / COLS;
		for (int l = (int)lines - 1; l >= 0 && row >= 0; l--) {
			unsigned n = 0;
			if (skip) {
				skip--;
				continue;
			}
			for (unsigned i = (unsigned)l * COLS; n < COLS && i < all; i++)
				b[n++] = i < w ? e->who[i] : i == w ? ':' : i == w + 1u ? ' ' : e->text[i - w - 2u];
			b[n] = 0;
			Print(row--, b, e->own ? COLOR_DIM : l ? COLOR_TEXT : COLOR_INFO);
		}
	}
	while (row >= 0)
		Print(row--, "", COLOR_TEXT);
	if (s_note) {
		Print(9, s_note, COLOR_WARN);
		return;
	}
	if (!s_link)
		Put(b, "WAITING FOR A PHONE");
	else if (!s_sub || !s_clock)
		Put(b, "CONNECTED...");
	else {
		o = Put(PutInt(b, s_peers), " HERE  ");
		o = PutInt(Put(o, "BAD "), s_bad % 1000);
		if (!s_msgs)
			Put(o, " 1 TALK");
	}
	Print(9, b, s_sub ? COLOR_RX : COLOR_DIM);
}

static void draw(void)
{
	char b[COLS + 1];

	if (s_full)
		Clear("BITCHAT", s_view == V_PEERS ? "WHO" : s_view == V_NICK ? "NAME" : s_view == V_WRITE ? "WRITE" : "");
	s_full = false;
	if (gBtRaw.acl != acl) {                    // nothing to show but why
		UI_PrintString(s_remote ? "REMOTE CONTROL HAS" : "NO BLUETOOTH IN THIS", 2, 40, COLOR_WARN, COLOR_BG, 1);
		UI_PrintString(s_remote ? "THE BLUETOOTH LINK" : "SYSTEM", 2, 51, COLOR_WARN, COLOR_BG, 1);
	} else if (s_view == V_CHAT)
		draw_chat();
	else if (s_view == V_PEERS) {
		for (int i = 0; i < PEERS; i++)
			Print(i, i < s_peers ? W->peer[i].nick : i ? "" : "NOBODY YET", i < s_peers ? COLOR_TEXT : COLOR_DIM);
	} else {
		const char *t = s_te.buf;
		unsigned n = long_of(t);
		for (int i = 0; i < 3; i++) {
			unsigned k = 0;
			for (unsigned j = (unsigned)i * COLS; k < COLS && j <= n; j++)
				b[k++] = j < n ? t[j] : '_';
			b[k] = 0;
			Print(1 + i, b, COLOR_TEXT);
		}
		Print(8, s_view == V_NICK ? "THE RADIO'S NAME" : "EVERYONE CAN READ IT", COLOR_DIM);
		Print(9, TEXT_ModeName(&s_te), COLOR_WARN);
	}
}

static AppsResult_t tick(bool full)
{
	if (full)
		s_full = true;
	if (gBtRaw.acl == acl) {
		bool link = BT_AclSend(0, 0, true) >= 0;
		if (link != s_link || gBtLe.conns != s_conns) {   // a phone came or went: all from the start
			s_conns = gBtLe.conns;
			s_link = link;
			s_sub = s_exec = false;
			s_mtu = 23;
			s_peers = 0;
			W->tx_n = W->tx_at = W->tx_left = W->in_n = 0;
			if (!link)
				W->ring_r = W->ring_w;
			s_dirty = true;
		}
		receive();
		if (s_link && s_sub && s_clock && (int32_t)(gAppsUptimeMs - s_ann) >= 0 && W->tx_at == W->tx_n)
			announce();
		pump();
	}
	if (s_dirty || s_full) {
		draw();
		s_dirty = false;
	}
	return APPS_STAY;
}

USER_APP("BITCHAT", enter, key, tick, leave, "1  WRITE\n2  WHO IS HERE\n3  YOUR NAME\n0  CLEAR\nUP DOWN  OLDER\n\nOPEN BITCHAT ON A\nPHONE NEAR THE RADIO");
