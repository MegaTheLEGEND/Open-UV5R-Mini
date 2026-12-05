/* Open-UV5R-Mini: is that cable traffic, or an unplugged plug's noise? (app/serialguard.c)
 *
 * The p3 CW build watched the K1 jack because its paddle screen sampled contacts inside its own keying waits; an
 * unplugged cable leaves the UART line at 00 or FF, and those isolated bytes must not stop a CW session, while a real
 * programming or monitor session must. This is that qualification, kept in the core as one more refusal check: an app
 * that asks to transmit (app/rf.c through APP_TxRefusal) is told CABLE when a session is confirmed, and SERIAL when
 * bytes just arrived and are not yet qualified. Parsing and the updater stay authoritative: this only says how long
 * to wait, never what the bytes were.
 *
 * What counts:
 *  - isolated 00/FF bytes (a few, spaced): contact noise, no effect beyond the burst it came in;
 *  - any other byte, or four or more bytes within 8 ms: suspect for 40 ms of quiet;
 *  - "PROGRAMCOLORPROU" (this firmware's hello) or "!" and two printable characters (the debug monitor): confirmed
 *    for 500 ms after the last byte of the session. A quiet line clears both at once.
 */
#ifndef APP_SERIALGUARD_H
#define APP_SERIALGUARD_H

#include <stdbool.h>
#include <stdint.h>

void SERIALGUARD_Feed(const uint8_t *data, unsigned n, uint32_t now_ms);   /* every cable byte, as it is read */
void SERIALGUARD_Reset(void);                                            /* at power-on */
bool SERIALGUARD_Confirmed(uint32_t now_ms);   /* a real session: a hello, or a monitor command */
bool SERIALGUARD_Blocked(uint32_t now_ms);     /* confirmed, or bytes that are not yet qualified */

#endif
