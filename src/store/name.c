/* Open-UV5R-Mini: the radio's name. See store/name.h.
 * The record, 32 bytes at 0xA800: 12 characters, zeros after the end, then 0x5A + their sum, the rest 0. */
#include <stdint.h>
#include "driver/extflash.h"
#include "driver/system.h"
#include "store/channels.h"
#include "store/name.h"
#include "store/settings.h"

#define AT STORE_LO
#ifdef CHANNELS_HOST_TEST
uint32_t gTestRandom;
#define RANDOM gTestRandom
#else
#define RANDOM (*(volatile uint32_t *)0x1E3B00u)   /* the chip's random numbers */
#endif
static const char WORDS[] = "BLUEGOLDCOLDFASTWILDCALMKINDLAZYBOLDPINKGRAYIRONWARMTINYLOUDEPIC"
                            "WOLFBEARHAWKLYNXFROGCRABDEERSEALCROWLIONGOATDUCKHAREMOTHTOADSWAN";

char gRadioName[16] = "UV5R-MINI";

static uint8_t sum_of(const uint8_t *r)
{
	uint8_t s = 0x5A;

	for (unsigned i = 0; i < NAME_LEN; i++)
		s = (uint8_t)(s + r[i]);
	return s;
}

static bool take(const uint8_t *r)
{
	if (r[0] <= ' ' || r[NAME_LEN] != sum_of(r))
		return false;
	for (unsigned i = 0; i < NAME_LEN; i++)
		if (r[i] > '~' || (r[i] && r[i] < ' '))
			return false;
	for (unsigned i = 0; i < NAME_LEN; i++)
		gRadioName[i] = (char)r[i];
	return true;
}

int NAME_Set(const char *name)
{
	uint8_t r[CHANNEL_SIZE] = { 0 };
	unsigned n = 0;

	while (*name == ' ')
		name++;
	for (; n < NAME_LEN && name[n]; n++)
		r[n] = (uint8_t)name[n];
	while (n && r[n - 1u] == ' ')
		r[--n] = 0;
	r[NAME_LEN] = sum_of(r);
	if (!take(r))
		return -1;
#if SETTINGS_ENABLE_SAVE
	return STORE_Put(AT, r);
#else
	return -1;
#endif
}

void NAME_Load(void)
{
	uint8_t r[CHANNEL_SIZE], all = 0xFF;
	char name[NAME_LEN + 1u];
	uint32_t v = 0;

	EXTFLASH_Read(AT, r, sizeof r);
	if (take(r))
		return;
	for (unsigned i = 0; i < sizeof r; i++)
		all &= r[i];
	for (unsigned i = 0; i < 9u; i++) {  /* and the clock */
		v = (v ^ RANDOM ^ SYSTEM_Raw()) * 2654435761u;
		v ^= v >> 15;
		SYSTEM_DelayUs(53);
	}
	for (unsigned i = 0; i < 4u; i++) {
		name[i] = WORDS[4u * (v & 15u) + i];
		name[5u + i] = WORDS[64u + 4u * (v >> 4 & 15u) + i];
	}
	name[4] = name[9] = ' ';
	name[10] = (char)('1' + (v >> 8 & 255u) % 9u);
	name[11] = (char)('0' + (v >> 16 & 255u) % 10u);
	name[12] = 0;
	if (all == 0xFF)
		(void)NAME_Set(name);
	else                                 /* something else is there: not written over by itself */
		for (unsigned i = 0; i < sizeof name; i++)
			gRadioName[i] = name[i];
}
