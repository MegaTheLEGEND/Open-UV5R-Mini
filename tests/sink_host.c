/* A pretend phone against the BT SPEAKER app's sink.c: SDP, the channels, AVDTP, then media frames cut into ACL packets, decoded with the
 * app's sbcdec.c. argv: a file of SBC, the file for the sound. Run by tests/sink_host.py. */
#include <stdio.h>
#include <string.h>
#include "sink.h"
#include "sbcdec.h"

static uint8_t got[16][256];
static unsigned ngot, fails;
#define OK(c, what) do { if (!(c)) { fails++; printf("FAIL %s\n", what); } } while (0)

static int out(uint16_t h, const uint8_t *f, uint16_t n)
{
	OK(h == 0x40 && n <= 256 && n == (f[0] | f[1] << 8) + 4, "a whole frame on the link");
	if (ngot < 16 && n <= 256)
		memcpy(got[ngot++], f, n);
	return 0;
}

static void l2(uint16_t cid, const uint8_t *d, uint16_t n, unsigned cut)   /* a frame to the radio, in ACL packets of cut bytes */
{
	uint8_t f[1100] = { (uint8_t)n, (uint8_t)(n >> 8), (uint8_t)cid, (uint8_t)(cid >> 8) };

	memcpy(f + 4, d, n);
	for (unsigned i = 0; i < n + 4u; i += cut)
		SPP_Acl(0x40, i ? 1 : 2, f + i, (uint16_t)(n + 4u - i < cut ? n + 4u - i : cut));
}

static uint16_t channel(uint16_t psm, uint16_t mine)   /* open one, both sides configured; its number there, 0: refused */
{
	uint8_t c[8] = { 2, 1, 4, 0, (uint8_t)psm, 0, (uint8_t)mine, 0 }, cf[12] = { 4, 2, 8, 0, 0, 0, 0, 0, 1, 2, 0xA0, 2 }, r[10] = { 5, 0, 6, 0 };
	uint16_t to;

	ngot = 0;
	l2(1, c, 8, 27);
	OK(ngot && got[0][4] == 3, "an answer to the connection");
	if (got[0][12] || got[0][13])
		return 0;
	to = (uint16_t)(got[0][8] | got[0][9] << 8);
	OK(ngot == 2 && got[1][4] == 4 && got[1][8] == mine, "its own configuration request");
	cf[4] = (uint8_t)to;
	r[1] = got[1][5];
	r[4] = (uint8_t)to;
	l2(1, cf, 12, 27);
	OK(ngot == 3 && got[2][4] == 5 && !got[2][12], "our configuration taken");
	l2(1, r, 10, 27);
	return to;
}

static const uint8_t *ask(uint16_t cid, const void *d, uint16_t n)
{
	ngot = 0;
	l2(cid, d, n, 27);
	OK(ngot == 1, "one answer");
	return got[0] + 4;
}

int main(int argc, char **argv)
{
	static const uint8_t sdp[] = { 6, 0, 1, 0, 15, 0x35, 3, 0x19, 0x11, 0x0B, 0xFF, 0xFF, 0x35, 5, 0x0A, 0, 0, 0xFF, 0xFF, 0 };
	static const uint8_t set[] = { 0x40, 3, 1 << 2, 5 << 2, 1, 0, 7, 6, 0, 0, 0x21, 0x15, 2, 35 };
	static const uint8_t bad[] = { 0x50, 3, 1 << 2, 5 << 2, 1, 0, 7, 6, 0, 0, 0x21, 0x15, 2, 53 };
	static const SppHost_t H = { out, 0, 0 };
	static uint8_t in[1 << 20];
	static SbcDec_t dec;
	const uint8_t *a;
	uint16_t s, sig, med, at, frames = 0;
	unsigned n, i = 0, seq = 0, cut = 27;
	FILE *f = argc > 2 ? fopen(argv[1], "rb") : 0, *g;

	if (!f)
		return 2;
	n = (unsigned)fread(in, 1, sizeof in, f);
	fclose(f);
	g = fopen(argv[2], "wb");
	SPP_Init(&H);
	SPP_LinkUp(0x40);
	s = channel(1, 0x50);
	OK(s, "the service search");
	a = ask(s, sdp, sizeof sdp);
	OK(a[0] == 7, "a list of attributes");
	for (at = 5; at < 100 && !(a[at] == 0x19 && a[at + 1] == 0x11 && a[at + 2] == 0x0B); at++) {}
	OK(at < 100, "an audio sink in it");
	a = ask(s, (const uint8_t[]){ 4, 0, 5, 0, 14, 0, 1, 0, 1, 3, 0xF0, 0x35, 5, 0x0A, 0, 0, 0xFF, 0xFF, 0 }, 19);
	OK(a[0] == 5, "the record by its handle");
	OK(!channel(0x17, 0x53), "remote control is refused");
	sig = channel(0x19, 0x51);
	OK(sig && sig != s, "the signals' channel");
	a = ask(sig, "\x00\x01", 2);
	OK(a[0] == 2 && a[1] == 1 && a[2] >> 2 == 1 && a[3] == 8, "one free audio sink");
	a = ask(sig, "\x10\x02\x04", 3);
	OK(a[0] == 0x12 && a[4] == 7 && a[6] == 0 && a[7] == 0 && a[8] == 0x3F && a[11] == 35, "it takes SBC");
	a = ask(sig, bad, sizeof bad);
	OK(a[0] == 0x53 && a[2] == 7 && SINK_State() == SINK_LINK, "a better quality than ours is refused");
	a = ask(sig, set, sizeof set);
	OK(a[0] == 0x42 && SINK_State() == SINK_CONFIG, "configured");
	a = ask(sig, "\x40\x07\x04", 3);
	OK(a[0] == 0x43, "no start before the opening");
	a = ask(sig, "\x50\x06\x04", 3);
	OK(a[0] == 0x52, "opened");
	med = channel(0x19, 0x52);
	OK(med == SINK_CID_MEDIA, "the sound's channel");
	OK(!channel(0x19, 0x54), "no third one");
	a = ask(sig, "\x60\x07\x04", 3);
	OK(a[0] == 0x62 && SINK_State() == SINK_STREAM, "playing");
	a = ask(sig, "\x70\x3F\x04", 3);
	OK(a[0] == 0x71, "a signal that does not exist");
	while (i < n) {                      /* the frames as a phone packs them */
		uint8_t m[SINK_MTU] = { 0x80, 0x60, (uint8_t)(seq >> 8), (uint8_t)seq };
		unsigned k, p = 13;
		int16_t pcm[128];
		uint16_t len;

		while (i < n && (k = SBCD_Size(in + i, n - i)) != 0 && i + k <= n && p + k <= SINK_MTU && m[12] < 15) {
			memcpy(m + p, in + i, k);
			p += k; i += k;
			m[12]++;
		}
		if (p == 13)
			break;
		seq++;
		frames = (uint16_t)(frames + m[12]);
		len = SINK_Media(m, (uint16_t)p, &at);
		OK(len == p - 13 && at == 13, "the sound in a media frame");
		for (unsigned q = 0; q < len; q += k) {
			unsigned c;

			k = SBCD_Size(m + at + q, len - q);
			c = SBCD_Decode(&dec, m + at + q, k, pcm);
			OK(c == 128, "a frame decoded");
			fwrite(pcm, 2, c, g);
		}
		l2(med, m, (uint16_t)p, cut);    /* and the host stack does not stumble over them */
		cut = cut == 27 ? 183 : 27;
	}
	{
		int16_t pcm[128];
		uint8_t d[200];

		memcpy(d, in, sizeof d);
		d[5] ^= 0x10;
		OK(SBCD_Decode(&dec, d, sizeof d, pcm) == 0, "a damaged frame is noticed");
	}
	a = ask(sig, "\x10\x09\x04", 3);
	OK(a[0] == 0x12 && SINK_State() == SINK_OPEN, "paused");
	a = ask(sig, "\x20\x08\x04", 3);
	OK(a[0] == 0x22 && SINK_State() == SINK_LINK, "closed");
	SPP_LinkDown();
	OK(SINK_State() == SINK_IDLE, "gone");
	fclose(g);
	printf("%s: %u frames of sound in %u packets\n", fails ? "FAIL" : "ok   the exchange with a pretend phone", frames, seq);
	return fails != 0;
}
