/* Open-UV5R-Mini: FM broadcast transmitter (ENABLE_APP_FMTX, off by default), on the AC695N's own FM block, from
 * JieLi's library (cpu.a fm_emitter.c, public BR23 SDK; read from its LLVM bitcode, 2026-11-27):
 *
 *   fm_emitter_set_ch(port)    which pin the transmitter drives: 0 = PB10, 1 = PB11 (PORTB DIR bit cleared, the
 *                              analog switch 0x1E1954 bit 13 or 14, high drive 0x1E5058/5C bit 11 for PB11)
 *   fm_emitter_init()          fm_rf_init(1) (the FM synthesiser's calibration, as for receiving), 92.0 MHz, its
 *                              interrupt 47 (fmtx_isr) and the transmit block (FM TX_CON0..TX_BASE_ADR, 0x1F5C34..)
 *   fm_emitter_set_freq(f)     f in 100 kHz (fm_set_freq(f * 100 kHz, 4, 1))
 *   fm_emitter_set_power(0..3) two bits (0x1E505C and 0x1E5058 bit 11: PB11's high drive)
 *   fm_emitter_set_data_cb(cb) cb(buf, 512) from the interrupt: fill one half of its 2 x 128-word ping-pong buffer
 *
 * On this board BOTH pins are the power circuit: PB10 holds the radio on, PB11 senses the power switch. PB10 is never
 * used (the radio would switch off). PB11 is the transmitter's output here; while it transmits the switch is read by
 * turning PB11 back to an input for a moment (FMTX_PowerSense). There is no antenna on PB11: the range is the trace
 * and the switch wiring, a few metres at most. Carrier, tone and Morse work on a
 * radio (Sean, 2026-11-29); the mic has not run on one. Sample format and rate are not in
 * the library: the callback fills 16-bit stereo frames (left, right) and the rate is measured from the interrupts.
 *
 * The mic (FMTX_MIC): PA1, where stock's VOX reads the mic, sampled by the 10-bit converter from Timer 1's interrupt at a
 * quarter of the frame rate (measured against the frames first, as the timer's clock differs while FM runs), through
 * radio/voice.c. Whether PA1 has the voice itself or only its loudness is not known: FMTX_Mic shows it. */
#ifndef PLATFORM_FMTX_H
#define PLATFORM_FMTX_H

#include <stdbool.h>
#include <stdint.h>

#define FMTX_MIN_KHZ  87500u
#define FMTX_MAX_KHZ 108000u
#define FMTX_POWER_MAX 3u

enum { FMTX_CARRIER, FMTX_TONE, FMTX_MORSE, FMTX_MIC, FMTX_WHATS };

bool     FMTX_Open(uint32_t khz, uint8_t power);   /* the FM receiver and key beeps must be closed first */
void     FMTX_Close(void);
bool     FMTX_IsOpen(void);
bool     FMTX_Tune(uint32_t khz);
void     FMTX_SetPower(uint8_t p);
void     FMTX_SetAudio(uint8_t what, uint16_t hz);  /* FMTX_CARRIER (silence), FMTX_TONE, FMTX_MORSE (keyed tone), FMTX_MIC */
void     FMTX_Key(bool on);                         /* the Morse key (main loop, every tick) */
uint32_t FMTX_Irqs(void);
uint32_t FMTX_RateHz(void);                         /* frames a second, measured (0 until a second has passed) */
void     FMTX_Second(void);                         /* once a second from the app: the rate */
/* The mic in the second before the last FMTX_Second: the lowest and highest sample (0..1023), how often it crossed its
 * middle (a voice or hum: hundreds a second; only a loudness level: a few), and the samples a second. */
typedef struct { uint16_t lo, hi, cross, rate; } FmtxMic_t;
void     FMTX_Mic(FmtxMic_t *m);
void     FMTX_MicSamples(uint16_t *v, unsigned n);  /* the last n, oldest first */
bool     FMTX_PowerSense(void);                     /* PB11 read as an input for a moment: true = switch off */

#endif
