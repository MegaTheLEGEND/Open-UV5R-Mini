/* Open-UV5R-Mini: what the radio hears, to the phone (the Remote page) over the Bluetooth link or the cable, while the page
 * asks for it ("!audio 1", app/monitor.c). Sean, 2026-12-03: "send audio picked up from wire i added as a stream over bt to my
 * phone ... and when a digital mode is active it sends only the voice frames ... but also send analog audio frames too".
 *
 *   analog   RX AUDIO (internal or PC6, 24 kHz), on the main screen while the squelch is open and no mode of an app
 *            runs: the wire is ours only then, an app or a mode that wants it gets it (AUDIO_Release)
 *   digital  the voice a mode app decodes and plays (FMRX_PcmPut, 8 kHz): only the voice, as only that is played
 *
 * Both go out at 6 kHz as IMA ADPCM, 4 bits a sample: 120 samples (20 ms) in a line "%", a counter digit, 4 characters of the
 * decoder's state at its start (the predictor, 16 bits, and the step index, 8), then 80 characters, six bits each as '0' + v
 * (0x30-0x6F), little end first; 50 lines a second, about 4.4 KB/s. Each line decodes by itself: a lost one is a gap. The page (web/lib/audio.js) decodes and plays it.
 * IMA ADPCM is the public Intel/DVI algorithm; the code is ours. */
#ifndef APP_AUDIOLINK_H
#define APP_AUDIOLINK_H

#include <stdbool.h>
#include <stdint.h>

#define AUDIO_RATE     6000u
#define AUDIO_FRAME    120u              /* samples a line */
#define AUDIO_LINE     (6u + AUDIO_FRAME / 2u * 4u / 3u)   /* "%", the counter, the state, 80 characters */

void AUDIO_Start(void);
void AUDIO_Stop(void);
bool AUDIO_On(void);
void AUDIO_Pcm8k(const int16_t *x, uint32_t n);   /* a mode's decoded voice (from FMRX_PcmPut) */
void AUDIO_Fm(const int16_t *x);          /* 32 frames of the FM radio's sound, from its interrupt (fmrx.c) */
void AUDIO_Tick(bool may_wire);          /* the main loop: the wire for analog when the main screen has the receiver */
void AUDIO_Release(void);                /* an app or a mode is about to take the wire */
bool AUDIO_Line(char *out);              /* the next line (AUDIO_LINE characters and a 0), or false */

#endif
