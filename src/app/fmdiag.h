/* Open-UV5R-Mini: the FM receiver's readouts for the FM BROADCAST app (app/fmdiag.c) */
#ifndef APP_FMDIAG_H
#define APP_FMDIAG_H

#include <stdbool.h>
#include <stdint.h>

void FMDIAG_Live(char diag[3][22]);      /* the live counters (DEBUG_ON only) */
void FMDIAG_Last(char diag[3][22]);      /* the last start's breadcrumbs: always with DEBUG_ON, else after a crash */
bool FMDIAG_Open(uint32_t khz, uint32_t mode);   /* FMRX_Open with the start's readouts */

#endif
