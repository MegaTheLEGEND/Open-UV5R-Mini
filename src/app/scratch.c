/* Open-UV5R-Mini: the scratch RAM. See app/scratch.h. */
#include "app/scratch.h"

uint8_t gScratch[SCRATCH_LEN] __attribute__((aligned(4)));

uint8_t *SCRATCH_Get(uint32_t *len)
{
	*len = sizeof gScratch;
	return gScratch;
}
