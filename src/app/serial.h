/* Open-UV5R-Mini: the programming cable's UART as a session for the app that is open (app/serial.c).
 *
 * An app had no way to the cable: programming (app/program.c) took it, and its bytes never reached an app. This is the
 * serial feature behind SYS_Feature(SYS_FEATURE_SERIAL, SERIAL_FEATURE_REV). It is for a serial tool on the K1 jack,
 * not for a second programming path.
 *
 * The session is the open app's, like the contacts (app/input.h). app.c opens it with the app, and a claim ends when
 * the app goes (leave, EXIT, eviction, the power switch, an empty battery) or into the background; only the app it is
 * open for ends its own claim, and a background app has no session at all.
 *
 * Programming always comes first. Every byte of the cable still goes through PROGRAM_PollBytes: a CHIRP hello starts a
 * programming session there, the app's claim ends at once (SERIAL_LinkTaken) and none of programming's bytes reach the
 * app; whatever programming did not take is the app's (SERIAL_Feed). A claim is refused while an update is coming in
 * (UPD_Busy), while the remote's picture is coming in (REMSET_Busy) or while a programming session runs (PROGRAM_Busy),
 * and every write checks the same three again: an update's bytes or the picture are not the app's either. So a session can never starve programming: the hello ends it, and programming's own bytes never
 * pass through it.
 *
 * The radio does not transmit while the cable is active (app.c, s_cable_used). That interlock is the core's and a
 * session does not change it. A debug build's monitor shares the cable: its '!' commands are bytes like any other, so
 * an open session sees them and the monitor sees the app's writes; a release build has no monitor.
 *
 * The session is the cable as the radio has it: PROGRAM_BAUD (115200), 8N1, no flow control. A byte that arrives while
 * nothing is claimed is dropped, not kept for later; read() starts at the claim. If more than SERIAL_RING bytes arrive
 * before the app reads them, the oldest go.
 */
#ifndef APP_SERIAL_H
#define APP_SERIAL_H

#include <stdbool.h>
#include <stdint.h>

#define SERIAL_FEATURE_REV 1u
#define SERIAL_FEATURE_MEMBERS 4u      /* claim, read, write, release: a member added at the end raises the revision */
#define SERIAL_FEATURE_MEMBERS_FIRST 4u /* what the first revision has: a member added raises the count and the revision */
#define SERIAL_RING 256u               /* bytes kept between the cable and the app's read() */

/* SYS_Feature(SYS_FEATURE_SERIAL, SERIAL_FEATURE_REV). Size first, then the revision; members are only added at the
 * end. All four are the open app's: another app's or a background tick gets nothing. */
typedef struct {
	uint16_t size;
	uint16_t rev;
	bool     (*claim)(void);                              /* false: no app open, already claimed, programming or an update */
	uint16_t (*read)(uint8_t *out, uint16_t max);          /* the bytes since the claim or the last call, up to max */
	uint16_t (*write)(const uint8_t *data, uint16_t len);  /* bytes sent; 0 when the session is not this app's */
	void     (*release)(void);
} SerialFeature_t;

/* An app reads these, so their layout is fixed: on a radio (4-byte pointers) the table is 20 bytes.
 * Adding a member at the end raises the member count and the revision together; anything else stops the build here. */
#ifdef __cplusplus
static_assert(SERIAL_FEATURE_REV != 1u || SERIAL_FEATURE_MEMBERS == SERIAL_FEATURE_MEMBERS_FIRST,
              "a member added at the end: raise SERIAL_FEATURE_REV, and record what the new one has");
static_assert(sizeof(void *) != 4 || sizeof(SerialFeature_t) == 4 + 4 * SERIAL_FEATURE_MEMBERS,
              "SerialFeature_t: the table's size and its member count do not agree");
#else
_Static_assert(SERIAL_FEATURE_REV != 1u || SERIAL_FEATURE_MEMBERS == SERIAL_FEATURE_MEMBERS_FIRST,
               "a member added at the end: raise SERIAL_FEATURE_REV, and record what the new one has");
_Static_assert(sizeof(void *) != 4 || sizeof(SerialFeature_t) == 4 + 4 * SERIAL_FEATURE_MEMBERS,
               "SerialFeature_t: the table's size and its member count do not agree");
#endif

/* The core's side: app.c opens and closes the feature with the app (the owner is the app, so only its own leaving
 * ends its claim), says when a background app is running, hands over the bytes programming did not take, and ends a
 * claim when programming or an update takes the link. */
void     SERIAL_Open(const void *owner);
void     SERIAL_Reset(const void *owner);
void     SERIAL_Foreground(bool fg);
void     SERIAL_Feed(const uint8_t *data, uint16_t len);
void     SERIAL_LinkTaken(void);
bool     SERIAL_Claimed(void);

/* What the app calls, through the table. */
bool     SERIAL_Claim(void);
uint16_t SERIAL_Read(uint8_t *out, uint16_t max);
uint16_t SERIAL_Write(const uint8_t *data, uint16_t len);
void     SERIAL_Release(void);

#endif
