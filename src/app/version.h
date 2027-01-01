/* Open-UV5R-Mini: firmware name and version, shown in MENU -> ABOUT.
 *
 * FW_VERSION is raised by hand when a build is handed out (major.minor.patch). FW_BUILD is the git commit the image
 * was built from, set by the Makefile ("-dirty" if there were uncommitted changes); "dev" when built without git. */
#ifndef APP_VERSION_H
#define APP_VERSION_H

#define FW_NAME    "OPEN UV5R MINI"
#if UI_LANGUAGE == 9
#define FW_AUTHOR  "ZH-HANS COMMUNITY"  /* shown under the version on MENU -> ABOUT in the zh build */
#endif
#define FW_VERSION "1.0.29b"
#include "variant.h"
#define FW_TARGET  (gVariant.target)     /* the only kind of radio this build is for (AGENTS.md rule 4) */

const char *VERSION_Build(void);
const char *VERSION_Show(void);        /* the tag's number, or the commit: what the screens show */

const char *VERSION_Radio(void);       /* stock base shown in ABOUT */
#if UI_LANGUAGE == 9
const char *VERSION_RadioBase(void);   /* the stock base alone, without the " HW V1.x" tail: "NRF V0.27" */
const char *VERSION_Commit(void);      /* the commit FW_BUILD was made from: "3be686e", "" when built without git */
const char *VERSION_Hardware(void);    /* the factory's hardware record as "V1.0" or "V1.7", "" when it says neither */
#endif

#endif
