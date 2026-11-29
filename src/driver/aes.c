/* Open-UV5R-Mini: the AC695N's AES-128 block. The registers are JieLi's JL_AES (br23.h, Apache-2.0) and the order is what
 * its Bluetooth library (Apache-2.0) does; our own code. Not tried on a radio yet, so AES_Test says whether it works.
 *   +0  CON     0x10 take the key, bit 5 still at it; 0x01 encrypt, bit 2 still at it
 *   +4  DATIN   the block, four words, the first byte lowest
 *   +8  KEY     the key, four words, the same way
 *   +C  ENCRES0 .. +18 ENCRES3: the answer backwards: its last byte is the lowest of ENCRES0 (docs/RE-NOTES.md) */
#include "driver/aes.h"
#include "driver/irq.h"

#define AES_BASE 0x1E4300u
#define AES_REG(o) (*(volatile uint32_t *)(AES_BASE + (o)))

static bool s_failed;

static void words(const uint8_t *b, uint32_t reg)
{
	for (unsigned i = 0; i < 16u; i += 4u)
		AES_REG(reg) = (uint32_t)b[i] | (uint32_t)b[i + 1u] << 8 | (uint32_t)b[i + 2u] << 16 | (uint32_t)b[i + 3u] << 24;
}

static void wait(uint32_t bit)
{
	for (unsigned n = 0; AES_REG(0) & bit; n++)
		if (n > 2000u) {
			s_failed = true;
			return;
		}
}

void AES_Encrypt(const uint8_t key[16], const uint8_t in[16], uint8_t out[16])
{
	uint32_t w[4], was;

	was = IRQ_Save();                    /* the Bluetooth controller uses the block too, from its interrupts */
	words(key, 8);
	AES_REG(0) = 0x10;
	wait(0x20);
	words(in, 4);
	AES_REG(0) = 1;
	wait(4);
	for (unsigned i = 0; i < 4u; i++)
		w[i] = AES_REG(0xCu + 4u * i);
	IRQ_Restore(was);
	for (unsigned i = 0; i < 16u; i++)
		out[15u - i] = s_failed ? 0 : (uint8_t)(w[i >> 2] >> 8u * (i & 3u));
}

bool AES_Failed(void) { return s_failed; }

bool AES_Test(void)
{
	/* FIPS-197 appendix C.1 */
	static const uint8_t want[16] = {
		0x69, 0xC4, 0xE0, 0xD8, 0x6A, 0x7B, 0x04, 0x30, 0xD8, 0xCD, 0xB7, 0x80, 0x70, 0xB4, 0xC5, 0x5A };
	uint8_t key[16], in[16], out[16];
	bool ok = true;

	s_failed = false;
	for (unsigned i = 0; i < 16u; i++) {
		key[i] = (uint8_t)i;
		in[i] = (uint8_t)(i * 0x11u);
	}
	AES_Encrypt(key, in, out);
	for (unsigned i = 0; i < 16u; i++)
		ok &= out[i] == want[i];
	return ok && !s_failed;
}
