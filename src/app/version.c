/* Open-UV5R-Mini: the build id (see app/version.h). The Makefile rebuilds this file every time. */
#include "app/version.h"

#ifndef FW_BUILD
#define FW_BUILD "dev"
#endif

/* in the system header (module/map.h): <tag|sha>[-dirty][-web-<compiler>][-c<switches>] (docs/PATCH-UPDATE.md) */
const char gSysBuild[40] __attribute__((section(".syshead.build"), used)) = FW_BUILD;
_Static_assert(sizeof(FW_BUILD) <= sizeof(gSysBuild), "FW_BUILD is longer than .syshead.build");

const char *VERSION_Build(void) { return FW_BUILD; }

/* What the radio shows as its version: the release's number when built from a tag, else the commit (FW_SHOW, made
 * from FW_BUILD by the Makefile). FW_VERSION (version.h) stays the number apps are checked against. */
#ifndef FW_SHOW
#define FW_SHOW FW_VERSION
#endif
const char *VERSION_Show(void) { return FW_SHOW; }
