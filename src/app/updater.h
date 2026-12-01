/* Open-UV5R-Mini: updates while the radio runs (docs/PATCH-UPDATE.md): a system patch or a single app, over the cable
 * or the Bluetooth serial link (BT SERIAL's REMOTE), as monitor commands (app/monitor.h):
 *
 *   !up info                   @sys kind=.. layout=.. api=.. build=.. sum=.. stage=.. batt=..
 *                              @mod <address> <id> <size> <crc> <name>, then @ver <id> <version>: a module (hex, 0102 = 1.2)
 *   !up note TEXT              one more line of what is new, for the question's screen (after ask)
 *   !up ask SYS N LABEL        shows UPDATE AVAILABLE on the radio: SYS 1 = the system too, N apps. The person at the
 *                              radio answers with its own keys (a key pressed over the link doesn't count)
 *                              With PC INSTALL on (gUpdAuto, hidden menu item) the cable needs no answer for apps of the
 *                              external flash: xmod only. At 2 (APPS + SYSTEM) also the system and apps of the chip's flash, when
 *                              ask said so. Deleting and Bluetooth are asked as ever; the core is never written here
 *   !up state                  @up idle | ask | go | no | busy
 *   !up sys LEN CRC OLD NEW STEPS KIND LAYOUT    (hex) a system patch follows; needs go
 *   !up mod ADDR LEN CRC       (hex) a module follows; needs go
 *   !up d OFF BASE64[=CCCC]    its bytes, in order; @up want OFF when it isn't the next or CCCC (the low half of the
 *                              bytes' CRC32) doesn't match
 *   !up end                    checks it; a module is written, a patch waits for the restart
 *   !up rm ADDR                takes a module out
 *   !up done                   restarts the radio if anything changed (the core copies a patch in first)
 *   !up bye                    forget it
 *
 * Nothing here can write the core with the cable update mode, nor the running system: driver/flash.c refuses. */
#ifndef APP_UPDATER_H
#define APP_UPDATER_H

#include <stdbool.h>
#include "app/apps.h"

extern const AppDef_t APP_UPDATE;        /* the screen */
bool UPD_WantsScreen(void);              /* an update is offered or coming in: show the screen */
#define UPD_AHEAD "3"                   /* lines of data a sender may send over Bluetooth without waiting (bt_le.c IN_N) */
extern uint8_t gUpdAuto;                 /* PC INSTALL: 0 ask, 1 apps, 2 apps + system; only the radio's own keys set it (app.c) */
bool UPD_Busy(void);                     /* bytes are coming in or being written: no transmitting */
bool UPD_KeepsLight(void);               /* an update is asked for or under way: the screen stays on */
const char *UPD_Delete(const AppDef_t *app);   /* takes the app out of the flash and the list: 0, or why not */
bool UPD_Command(const char *args);      /* "!up ..." ; false = @err */

#endif
