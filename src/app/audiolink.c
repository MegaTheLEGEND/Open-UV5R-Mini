/* Open-UV5R-Mini: what the radio hears, to the phone. See app/audiolink.h. */
#include "app/audiolink.h"
#include "app/rxinput.h"
#include "driver/wire.h"
#include "radio/radio.h"

#define FRAME_B (AUDIO_FRAME / 2u)       /* bytes a line */
#define FRAMES 8u
#define RING (FRAMES * FRAME_B)           /* ADPCM bytes: 960 samples, 160 ms */

static volatile uint32_t s_in, s_out;    /* bytes of s_ring; s_in written in the wire's interrupt or the main loop */
static uint8_t  s_ring[RING];
static bool     s_on, s_wire;            /* s_wire: the wire is ours */
static uint8_t  s_half, s_byte;          /* a byte's first sample waiting */
static int16_t  s_pred;
static uint8_t  s_index;
static uint8_t  s_seq;
static struct { int16_t pred; uint8_t index; } s_st[FRAMES];   /* the encoder at each frame's start */
static int32_t  s_sum, s_dc;             /* the wire: 4 samples a 6 kHz one; its rest taken out */
static uint8_t  s_n4;
static uint8_t  s_phase;                 /* 8 kHz to 6: 3 of every 4 */

static const int16_t STEP[89] = {
	7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118,
	130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060,
	1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484,
	7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767,
};
static const int8_t MOVE[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };

static uint8_t encode(int32_t x)         /* one sample to 4 bits (IMA ADPCM) */
{
	int32_t step = STEP[s_index], d = x - s_pred, diff = step >> 3;
	uint8_t c = 0;

	if (d < 0) {
		c = 8;
		d = -d;
	}
	if (d >= step) { c |= 4; d -= step; diff += step; }
	step >>= 1;
	if (d >= step) { c |= 2; d -= step; diff += step; }
	step >>= 1;
	if (d >= step) { c |= 1; diff += step; }
	int32_t p = s_pred + (c & 8 ? -diff : diff);
	s_pred = (int16_t)(p > 32767 ? 32767 : p < -32768 ? -32768 : p);
	int i = s_index + MOVE[c & 7];
	s_index = (uint8_t)(i < 0 ? 0 : i > 88 ? 88 : i);
	return c;
}

static void put(int32_t x)               /* a 6 kHz sample into the ring */
{
	if (!s_half && s_in % FRAME_B == 0u) {   /* a frame's first: the decoder starts from here */
		uint16_t f = (uint16_t)(s_in / FRAME_B % FRAMES);
		s_st[f].pred = s_pred;
		s_st[f].index = s_index;
	}
	uint8_t c = encode(x > 32767 ? 32767 : x < -32768 ? -32768 : x);

	if (!s_half) {
		s_byte = c;
		s_half = 1;
		return;
	}
	s_half = 0;
	if ((s_in - s_out) >= RING)  /* the phone is behind: the oldest goes */
		s_out = s_out + FRAME_B;
	s_ring[s_in % RING] = (uint8_t)(s_byte | c << 4);
	s_in = s_in + 1u;
}

static void tap(const int16_t *x, uint32_t n)   /* the wire, 24 kHz, in its interrupt */
{
	for (uint32_t i = 0; i < n; i++) {
		s_sum += x[i];
		if (++s_n4 < 4u)
			continue;
		s_n4 = 0;
		s_dc += (s_sum - s_dc) >> 7;     /* the wire's rest, slowly */
		put((s_sum - s_dc) / 2);         /* 4 samples of up to +-8192: about the range of 16 bits */
		s_sum = 0;
	}
}

/* the FM radio, 32 left/right frames at 37 500 a second, in its interrupt, down to 6 kHz: 4 samples of every 25, after two one-pole low-passes
 * at about 2 kHz (what lies over 3 kHz would fold back as noise). The wire's variables: the two never run together. */
void AUDIO_Fm(const int16_t *x)
{
	if (!s_on || s_wire)
		return;
	for (uint32_t i = 0; i < 32u; i++) {
		s_sum += ((int32_t)x[2u * i] * 256 - s_sum) >> 2;
		s_dc += (s_sum - s_dc) >> 2;
		s_n4 = (uint8_t)(s_n4 + 4u);
		if (s_n4 < 25u)
			continue;
		s_n4 = (uint8_t)(s_n4 - 25u);
		put(s_dc >> 8);
	}
}

void AUDIO_Pcm8k(const int16_t *x, uint32_t n)
{
	if (!s_on)
		return;
	for (uint32_t i = 0; i < n; i++)
		if (++s_phase & 3u)              /* 3 of 4: 6 kHz (the voice is narrower than 3 kHz) */
			put(x[i]);
}

static void wire(bool on)
{
	if (on == s_wire)
		return;
	s_sum = s_dc = 0;
	s_n4 = 0;
	if (on)
		s_wire = WIRE_StartRx(tap);
	else {
		WIRE_Stop();
		s_sum = s_dc = 0;
		s_n4 = 0;
		s_wire = false;
	}
}

void AUDIO_Release(void) { wire(false); }

void AUDIO_Tick(bool may_wire)
{
	if (s_on && may_wire && (RADIO_State() == RADIO_RX || RADIO_State() == RADIO_RX_OPEN))
		RXIN_Need();                     /* with a station on too: a constant one never closes the squelch, and Listen heard an absent wire */
	wire(s_on && may_wire && RADIO_State() == RADIO_RX_OPEN && (s_wire || !WIRE_On()));
}

void AUDIO_Start(void)
{
	if (s_on)
		return;
	s_in = s_out = 0;
	s_half = 0;
	s_pred = 0;
	s_index = 0;
	s_on = true;
}

void AUDIO_Stop(void)
{
	wire(false);
	s_on = false;
}

bool AUDIO_On(void) { return s_on; }

bool AUDIO_Line(char *out)
{
	uint32_t at = s_out;

	if (!s_on || (s_in - at) < FRAME_B)
		return false;
	*out++ = '%';
	*out++ = "0123456789ABCDEF"[s_seq++ & 15u];
	{
		uint16_t f = (uint16_t)(at / FRAME_B % FRAMES);
		uint32_t v = (uint16_t)s_st[f].pred | (uint32_t)s_st[f].index << 16;
		for (unsigned j = 0; j < 4u; j++, v >>= 6)
			*out++ = (char)('0' + (v & 63u));
	}
	for (unsigned k = 0; k < FRAME_B; k += 3u) {   /* 3 bytes, 4 characters */
		uint32_t v = s_ring[(at + k) % RING] | (uint32_t)s_ring[(at + k + 1u) % RING] << 8 | (uint32_t)s_ring[(at + k + 2u) % RING] << 16;
		for (unsigned j = 0; j < 4u; j++, v >>= 6)
			*out++ = (char)('0' + (v & 63u));
	}
	*out = 0;
	s_out = at + FRAME_B;
	return true;
}
