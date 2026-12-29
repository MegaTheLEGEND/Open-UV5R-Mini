/* Open-UV5R-Mini: which input a receiver app listens on (docs/RX-WIRE.md).
 *
 * RX AUDIO is AUTO unless the user says otherwise: the wire to PC6 if the radio has it, else the internal input. The radio
 * chip makes a 1000 Hz tone with the speaker's amplifier off, and the converter looks for it on PC6: 126 steps with the wire,
 * 0.0 without (one NRF radio of each kind, tests/wiretone_app.c, 2026-12-27). Not a low tone: a wire on the far side of the
 * capacitor, or a weak one, loses that and still reads DMR (a user's radio, 2026-12-28), and to call it missing costs its owner the
 * voice. A wire that gives less than 2 steps here is too weak to read any signal. Nothing is transmitted: REG_30 = 0x0302 has
 * no VCO and no PA bits. */
#ifndef APP_RXINPUT_H
#define APP_RXINPUT_H

#include <stdbool.h>
#include <stdint.h>

/* Looks for the wire again, about 0.6 s. False: it cannot look now (transmitting, the receiver off or held by an app). */
bool RXIN_Look(void);
/* Looks only if AUTO has no answer yet since power-on. */
void RXIN_Need(void);
/* An app opens: its name, the check and what it found, about 2 s. voice: the app plays decoded voice with the wire.
 * True: it listens on the internal input. */
bool RXIN_Open(const char *name, bool voice);

#endif
