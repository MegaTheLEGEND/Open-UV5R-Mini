/* Open-UV5R-Mini: the apps kept in the external flash (docs/PATCH-UPDATE.md, "The shelf").
 *
 * The CPU can't run from there. Opening one copies it into the run slot (map.h MAP_RUN) and runs it from that; it stays there until
 * another one is opened, so the same app again costs nothing. They are all linked for the run slot, so any number of them fits.
 *
 * The area (driver/extflash.h EXTFLASH_APPS_LO) in 4 KB sectors: the first says that it is ours. An app has whole sectors: a page
 * with its ShelfHead_t, written last, then its image as a module (map.h ModHead_t). */
#ifndef MODULE_SHELF_H
#define MODULE_SHELF_H

#include <stdbool.h>
#include <stdint.h>
#include "app/apps.h"
#include "module/map.h"

#define MOD_DEF_LEN       32u           /* AppDef_t in an image: its length, where ptt_stays is */
#define MOD_DEF_PTT_STAYS 21u
#define SHELF_MAX     32
#define SHELF_SECTORS 255u              /* for apps */
#define SHELF_MAGIC   0x31504158u       /* "XAP1" */

typedef struct {
	uint32_t magic, size, crc;          /* of the image */
	uint8_t  id, flags, sectors, zero;  /* MOD_F_*; with the head's page */
	uint16_t ver, layout, api_major, api_count;
	char     name[16];
	uint32_t check;                     /* CRC32 of the rest */
} ShelfHead_t;

/* What the system knows of one. While it isn't in the run slot its address stands for its AppDef_t, of which only the name is there. */
typedef struct {
	const char *name;
	char        text[13];
	uint8_t     id, flags, sectors;
	uint32_t    crc;
	uint16_t    ver, size;
	uint16_t    api_major, api_count;
	uint8_t     sector;
} ShelfApp_t;

void              SHELF_Init(void);      /* at power-on: what is there */
const ShelfApp_t *SHELF_App(int i);      /* 0 after the last */
uint32_t          SHELF_Free(void);      /* sectors */
/* These return 0, or why not */
const char       *SHELF_Put(const uint8_t *image, uint32_t size, uint32_t crc);   /* one that SHELF_Fits */
const char       *SHELF_Remove(uint8_t id);
const char       *SHELF_Load(const ShelfApp_t *a);   /* into the run slot, if it isn't there. The caller sees that nothing in it is in use */
/* May this go on the shelf? A module for the run slot with RAM of the shared area. (Not which system it needs.) */
bool              SHELF_Fits(const uint8_t *image, uint32_t size);

#endif
