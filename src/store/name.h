/* Open-UV5R-Mini: the radio's name: what it is called over Bluetooth and in the messages it sends. Made up of two words and a
 * number when the radio has none, changed with MENU -> SYSTEM -> RADIO NAME. In the external flash (store/channels.h). */
#ifndef STORE_NAME_H
#define STORE_NAME_H

#include <stdbool.h>

#define NAME_LEN 12u                     /* characters */
extern char gRadioName[16];              /* never empty */

void NAME_Load(void);                    /* at start-up: the one kept, or a new one, kept if the place is empty */
int  NAME_Set(const char *name);         /* cut at 12, no spaces around it. 0: kept */

#endif
