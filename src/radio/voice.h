/* The three external editors own their records. The radio keeps a checked
 * copy in RAM for normal analog FM, independent of any running app. */
#ifndef RADIO_VOICE_H
#define RADIO_VOICE_H

#include <stdbool.h>
#include <stdint.h>
#include "radio/rxtune.h"

#define VOICE_MIC_TAG 0x3151454Du  /* MEQ1 */
#define VOICE_RX_TAG  0x31514552u  /* REQ1 */
enum { VOICE_NONE, VOICE_MIC, VOICE_RX, VOICE_TUNER };
typedef struct { uint8_t preset; int8_t custom[5]; } MicRecord;
typedef struct { uint8_t preset; int8_t custom[6]; } RxRecord;
typedef struct { MicRecord mic; RxRecord rx; TuneRecord tuner; } VoiceProfiles;

void VOICE_Load(const VoiceProfiles *p);
void VOICE_Off(void);
/* A mode of an app (MODULATION: DMR, APRS, ...) reads the received audio: no RX profile while it runs. True: one is set,
 * so RADIO_Apply() is needed when the mode ends. The receive filters (REG_2B bits 8-10) are put back as they were. */
bool VOICE_Hold(bool on);
void VOICE_Receive(void);
void VOICE_Transmit(void);
void VOICE_Squelch(uint8_t *open, uint8_t *close);
unsigned VOICE_FadeTicks(void);
#endif
