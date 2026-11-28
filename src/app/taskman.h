/* Open-UV5R-Mini: TASK MANAGER (MENU, SYSTEM): RAM, storage, what is running and the apps in the radio. */
#ifndef APP_TASKMAN_H
#define APP_TASKMAN_H

#include "app/apps.h"

extern const AppDef_t APP_TASKS;
const AppDef_t *TASKS_Chosen(void);      /* the app picked when it closed, once, or 0 */
void TASKS_PaintStack(void);             /* at power-on: so the most stack ever used can be seen */
extern uint8_t gCpuLoad;                 /* percent of the time the main loop is at work (main.c) */

#endif
