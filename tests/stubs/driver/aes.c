/* for tests/extra_host.py: not AES, the block is only copied about */
#include <stdbool.h>
#include <stdint.h>
void AES_Encrypt(const uint8_t key[16], const uint8_t in[16], uint8_t out[16])
{
	for (int i = 0; i < 16; i++)
		out[i] = (uint8_t)((in[i] ^ key[(i * 7 + 3) & 15]) * 5 + i);
}
bool AES_Failed(void) { return false; }
bool AES_Test(void) { return true; }
