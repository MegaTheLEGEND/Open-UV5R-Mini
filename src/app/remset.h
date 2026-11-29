/* Open-UV5R-Mini: the settings and the power-on picture over the remote link, for the web page's Tools tab
 * (web/lib/settings.js). The radio says itself what it has: the rows are the menu's own (app.c SECTIONS), so a row
 * added to the menu shows up on the page, and one that isn't in the build, or whose app isn't in the radio, doesn't.
 * Commands of app/monitor.h ('!' lines, '@' answers):
 *
 *   !set                      @conf save=0|1 boot=BYTES, then @sec N ROWS NAME for each section with settings
 *   !set sec N [FROM]         its rows from the FROMth: @set ID KIND A B NAME|VALUE; @more: there are more
 *   !set opt ID [FROM]        the choices of a list row: @opt a|b|c; @more
 *   !set put ID VALUE         changes it and answers with the row as it is now (kept like a change on the radio)
 *   !boot r OFF [LINES]       96 bytes of the power-on picture a line: @d OFF base64
 *   !boot w OFF base64        up to 96 bytes of it
 *   !boot end                 writes what is still in memory
 *
 *   KIND  list (A choices, B the one set, -1 = none of them; VALUE in put: its number), text (A the longest),
 *         num (whole, A to B; a unit may follow in VALUE), dec (with a point, A to B), step (put + or -)
 */
#ifndef APP_REMSET_H
#define APP_REMSET_H

#include <stdbool.h>
#include <stdint.h>

/* 0 = done, else why not (after "@err ") */
const char *REMSET_Command(const char *args);
const char *REMSET_Boot(const char *args);
bool        REMSET_Busy(void);           /* a picture is coming in: read the link faster */

/* ---- what the radio has (app.c) */
enum { SETK_LIST, SETK_TEXT, SETK_NUM, SETK_DEC, SETK_STEP };
typedef struct {
	const char *name, *value;
	uint8_t     kind;
	int         a, b;
	char        buf[32];                 /* for value */
} SetRow_t;
int         SETLIST_Sections(void);
const char *SETLIST_Section(int sec);
int         SETLIST_Row(int sec, int r);     /* the id of its r-th setting; -1 after the last */
bool        SETLIST_Get(int id, SetRow_t *o);
const char *SETLIST_Option(int id, int k, char b[24]);
const char *SETLIST_Put(int id, const char *v);   /* 0, or why not */

#endif
