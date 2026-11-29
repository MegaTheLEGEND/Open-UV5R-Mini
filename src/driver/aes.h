/* Open-UV5R-Mini: the AC695N's AES-128 block (driver/aes.c). */
#ifndef DRIVER_AES_H
#define DRIVER_AES_H

#include <stdbool.h>
#include <stdint.h>

/* one block, FIPS-197 byte order; zeros if the hardware doesn't answer */
void AES_Encrypt(const uint8_t key[16], const uint8_t in[16], uint8_t out[16]);
/* a known block comes out right: AES_Encrypt is only to be trusted after this */
bool AES_Test(void);
/* it did not answer once since AES_Test */
bool AES_Failed(void);

#endif
