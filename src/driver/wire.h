/* Open-UV5R-Mini: the receive-audio wire (docs/RX-WIRE.md), read 24 000 times a second.
 *
 * On a radio with the wire, the radio chip's audio reaches PC6 (pin 34). Timer 1 (0x1E0500, the crystal / 4; stock used the same timer
 * and interrupt 5 to sample its ADC, RE-NOTES "Sampling beside it") interrupts 24 000 times a second; each time the SAR converter's
 * result on channel 11 is taken and the next conversion started (control word 0x004A: 4 us). Every 32 samples the tap gets them, in
 * the interrupt: (reading - 512) * 16, so the wire's rest (about 470) is a little below 0. A radio without the wire gives the pin's
 * drift: nothing a decoder will find.
 *
 * ADC_Sum (the battery, VOX) pauses it for its own reading and puts the last sample in place of those missed, so the timing stays.
 * So does the interrupt itself when something held it off for longer than a sample (Bluetooth's advertising). */
#ifndef DRIVER_WIRE_H
#define DRIVER_WIRE_H

#include <stdbool.h>
#include <stdint.h>

#define WIRE_RATE  24000u
#define WIRE_BLOCK 32u

typedef void (*WireTap_t)(const int16_t *x, uint32_t n);

/* SSTV, Listen and the optional decoder interface share the selected input.
 * Legacy WIRE_Start users expect PC6 and simultaneous PCM playback. */
enum { RX_AUDIO_AUTO, RX_AUDIO_INTERNAL, RX_AUDIO_WIRE, RX_AUDIO_COUNT };   /* as saved (app.c): the order stays */
extern uint8_t gRxAudio;
/* AUTO takes the wire if app/rxinput.h found it, and PC6 as long as nobody has looked. */
enum { WIRE_NOT_LOOKED, WIRE_THERE, WIRE_NONE };
extern uint8_t gWireFound;
bool     WIRE_StartRx(WireTap_t tap);
bool     WIRE_OnInternal(void);          /* the sampler runs on the internal input */
#define RX_AUDIO_FEATURE_REV 2u
/* Start once, then use WIRE_Count, WIRE_Filled and WIRE_Stop as usual.
 * internal() reports the current capture or, when idle, the next input.
 * The right DAC is unavailable for speech during internal capture. */
typedef struct {
	uint16_t size, rev;
	bool (*start)(WireTap_t tap);
	bool (*internal)(void);
	bool (*open)(const char *name, bool voice);   /* RXIN_Open (app/rxinput.h): looks for the wire and says what it found */
} RxAudioFeature_t;
extern const RxAudioFeature_t RX_AUDIO_FEATURE;

bool     WIRE_Start(WireTap_t tap);      /* false: it already runs for another */
void     WIRE_Stop(void);
void     WIRE_Irq(void);                 /* its interrupt on again, if it runs: the DAC opening or closing puts every interrupt off (fmrx.c) */
bool     WIRE_On(void);
uint32_t WIRE_Count(void);               /* samples since WIRE_Start (missed ones counted, filled in) */
uint32_t WIRE_Filled(void);              /* of those, the ones filled in: for ADC_Sum, or the interrupt came late */
extern void (*volatile gWireAfter)(void);   /* the system's: called in the interrupt after each block (the DAC's feed, fmrx.c) */

/* driver/adc.c's */
bool     WIRE_Pause(void);               /* true: it ran (give it to WIRE_Resume) */
void     WIRE_Resume(bool was);
#endif
