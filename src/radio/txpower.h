#ifndef RADIO_TXPOWER_H
#define RADIO_TXPOWER_H
#include <stdint.h>
#include <stdbool.h>
/* Private v1 table. Point = TX frequency in 10 Hz, bit 31 for LOW.
 * info returns the calibrated ceiling, active is zero or the selected bias
 * (256 when locked on a different point). Only (0,0) clears the profile. */
typedef struct {
	uint16_t size, rev;
	uint32_t (*info)(uint32_t *active);
	bool (*apply)(uint32_t point, unsigned bias);
} TxPowerApi;
#define TXPOWER_ID 0xD517u
extern const TxPowerApi RADIO_POWER_API;
/* Independent table: 1.0 checks the exact size and revision of its own.
 * A setting is bias in bits 0..7, Gain2 in 8..10 and Gain1 in 11..13.
 * Zero restores the channel. The system owns both control bits of REG_36.
 * info returns the maximum setting and reports 0xFFFF for a mismatched point. */
#define TXGAIN_ID 0xD518u
extern const TxPowerApi RADIO_GAIN_API;
uint32_t RADIO_TxPoint(void);
char RADIO_PowerLetter(uint32_t point);
/* NULL means normal HIGH/LOW handling. Otherwise show the returned notice. */
const char *RADIO_NextPower(const uint16_t levels[3]);
#endif
