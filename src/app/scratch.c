/* Open-UV5R-Mini: the scratch RAM. See app/scratch.h. */
#include "app/scratch.h"

uint8_t gScratch[SCRATCH_LEN] __attribute__((aligned(4)));
