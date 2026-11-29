/* Open-UV5R-Mini: the apps there are (docs/PATCH-UPDATE.md). Each app is a module of its own in flash, found at
 * power-on by its header (module/map.h), so one can be put in, replaced or taken out without touching the rest. The FM
 * radio is part of the system. The system knows an app only by its id (modules.h MOD_*). */
#ifndef MODULE_LOADER_H
#define MODULE_LOADER_H

#include <stdbool.h>
#include "app/apps.h"
#include "module/map.h"
#include "module/modules.h"

#define MODULES_MAX 51

void             MODULES_Init(void);            /* at power-on: finds them and sets up their RAM */
bool             MODULES_Good(const ModHead_t *h);
int              MODULES_Count(bool bt);        /* shown under APPS (false) or BLUETOOTH (true) */
const AppDef_t  *MODULES_At(bool bt, int i);
const AppDef_t  *MODULES_Find(uint8_t id);      /* 0: not there */
void             MODULES_Open(const AppDef_t *def);   /* before an app opens: the shared RAM is its own now */
uint8_t          MODULES_Id(const AppDef_t *def);
const ModHead_t *MODULES_HeadOf(const AppDef_t *def);   /* 0: part of the system, or not there */
void             MODULES_Drop(const ModHead_t *h);      /* it was taken out of the flash: out of the list too */
const char      *MODULES_Name(const ModHead_t *h);
const ModHead_t *MODULES_Head(int i);           /* the i-th module, 0 after the last */

#endif
