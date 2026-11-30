/* Open-UV5R-Mini: the apps kept in the external flash. See module/shelf.h. */
#include "module/shelf.h"
#include "app/app.h"
#include "driver/extflash.h"
#include "driver/flash.h"
#include "driver/system.h"
#include "module/loader.h"
#include "patch/patch.h"
#include "store/settings.h"

#if defined SPLIT_IMAGE && SETTINGS_ENABLE_SAVE
#define PAGE 256u
_Static_assert(sizeof(void *) != 4 || (sizeof(AppDef_t) == MOD_DEF_LEN && __builtin_offsetof(AppDef_t, ptt_stays) == MOD_DEF_PTT_STAYS),
               "AppDef_t changed");
static ShelfApp_t s_app[SHELF_MAX] __attribute__((section(".ram2.shelf")));
static uint8_t    s_n;
static uint8_t    s_page[PAGE] __attribute__((aligned(4), section(".ram2.shelf")));
static const char MARK[16] = "UV5R-MINI APPS1";

static uint32_t at(uint32_t sector) { return EXTFLASH_APPS_LO + sector * MAP_SECTOR; }

static bool same(const void *a, const void *b, uint32_t n)
{
	const uint8_t *p = a, *q = b;

	while (n--)
		if (*p++ != *q++)
			return false;
	return true;
}

static uint32_t head_check(const ShelfHead_t *h) { return PATCH_Crc32(0, (const uint8_t *)h, sizeof *h - 4u); }

static bool head_good(const ShelfHead_t *h)
{
	return h->magic == SHELF_MAGIC && h->check == head_check(h) && h->size >= sizeof(ModHead_t) && h->size <= MAP_RUN_LEN
	       && h->sectors == (h->size + PAGE + MAP_SECTOR - 1u) / MAP_SECTOR && h->name[0] && !h->name[12];
}

static bool ours(void)
{
	if (EXTFLASH_ReadId() != EXTFLASH_ID)
		return false;
	EXTFLASH_Read(EXTFLASH_APPS_LO, s_page, sizeof MARK);
	return same(s_page, MARK, sizeof MARK);
}

static void note(const ShelfHead_t *h, uint32_t sector)
{
	ShelfApp_t *a = &s_app[s_n++];

	for (unsigned i = 0; i < sizeof a->text; i++)
		a->text[i] = h->name[i];
	a->name = a->text;
	a->id = h->id;
	a->flags = h->flags;
	a->sectors = h->sectors;
	a->crc = h->crc;
	a->ver = h->ver;
	a->size = (uint16_t)h->size;
	a->api_major = h->api_major;
	a->api_count = h->api_count;
	a->sector = (uint8_t)sector;
}

void SHELF_Init(void)
{
	s_n = 0;
	if (!ours())
		return;
	for (uint32_t s = 1; s <= SHELF_SECTORS && s_n < SHELF_MAX; s++) {
		const ShelfHead_t *h = (const ShelfHead_t *)(const void *)s_page;
		bool twice = false;

		EXTFLASH_Read(at(s), s_page, sizeof *h);
		if (!head_good(h) || s + h->sectors > SHELF_SECTORS + 1u)
			continue;
		for (unsigned i = 0; i < s_n; i++)   /* the power went while it was being replaced */
			twice = twice || s_app[i].id == h->id;
		if (!twice)
			note(h, s);
		s += h->sectors - 1u;
	}
}

const ShelfApp_t *SHELF_App(int i) { return i >= 0 && i < s_n ? &s_app[i] : 0; }

/* the first place of so many free sectors; 0: none */
static uint32_t room(uint32_t n)
{
	uint32_t from = 1;

	for (uint32_t s = 1; s <= SHELF_SECTORS; s++) {
		for (unsigned i = 0; i < s_n; i++)
			if (s >= s_app[i].sector && s < (uint32_t)s_app[i].sector + s_app[i].sectors) {
				s = s_app[i].sector + s_app[i].sectors - 1u;
				from = s + 1u;
				break;
			}
		if (s + 1u >= from + n)
			return from;
	}
	return 0;
}

uint32_t SHELF_Free(void)
{
	uint32_t n = SHELF_SECTORS;

	for (unsigned i = 0; i < s_n; i++)
		n -= s_app[i].sectors;
	return n;
}

bool SHELF_Fits(const uint8_t *image, uint32_t size)
{
	const ModHead_t *h = (const ModHead_t *)(const void *)image;

	return size >= sizeof *h && size <= MAP_RUN_LEN && h->magic == MOD_MAGIC && h->layout == MAP_LAYOUT && h->size == size
	       && (h->flags & (MOD_F_RUN | MOD_F_SHARED)) == (MOD_F_RUN | MOD_F_SHARED) && !(h->def & 3u)
	       && h->def > MAP_RUN && h->def < MAP_RUN + size && MAP_RUN + size - h->def >= MOD_DEF_LEN
	       && h->data_start >= MOD_RAM && h->data_end >= h->data_start && h->bss_end >= h->data_end
	       && h->bss_end <= MOD_RAM + MOD_RAM_SHARED && h->data_load >= MAP_RUN && h->data_load <= MAP_RUN + size
	       && h->data_end - h->data_start <= MAP_RUN + size - h->data_load;
}

/* The area is blank on the radios looked at; whatever is there on another one isn't ours to erase. */
static const char *claim(void)
{
	if (ours())
		return 0;
	for (uint32_t a = EXTFLASH_APPS_LO; a < EXTFLASH_APPS_HI; a += PAGE) {
		EXTFLASH_Read(a, s_page, PAGE);
		for (unsigned i = 0; i < PAGE; i++)
			if (s_page[i] != 0xFFu)
				return "memory in use";
		if (!(a & (MAP_SECTOR - 1u)))
			SYSTEM_WatchdogClear();
	}
	return EXTFLASH_Program(EXTFLASH_APPS_LO, (const uint8_t *)MARK, sizeof MARK) ? "memory write" : 0;
}

static const char *take_out(uint8_t id)
{
	for (unsigned i = 0; i < s_n; i++)
		if (s_app[i].id == id) {
			if (EXTFLASH_Erase4K(at(s_app[i].sector)))
				return "memory erase";
			for (s_n--; i < s_n; i++) {
				s_app[i] = s_app[i + 1u];
				s_app[i].name = s_app[i].text;
			}
			return 0;
		}
	return "no app there";
}

const char *SHELF_Remove(uint8_t id)
{
	const char *why;

	MODULES_Evict();
	why = take_out(id);
	MODULES_Reshelve();
	return why;
}

/* the app's name, 1 to 12 characters, into h */
static bool name_of(const uint8_t *image, uint32_t size, ShelfHead_t *h)
{
	const ModHead_t *m = (const ModHead_t *)(const void *)image;
	uint32_t p = *(const uint32_t *)(const void *)(image + (m->def - MAP_RUN)) - MAP_RUN;

	for (unsigned i = 0; i < 13u && p < size && size - p > i; i++) {
		char c = (char)image[p + i];
		if (!c)
			return i > 0;
		if (i == 12u || c < ' ' || c > '~')
			break;
		h->name[i] = c;
	}
	return false;
}

static const char *put(const uint8_t *image, uint32_t size, uint32_t crc)
{
	const ModHead_t *m = (const ModHead_t *)(const void *)image;
	uint32_t n = (size + PAGE + MAP_SECTOR - 1u) / MAP_SECTOR, s;
	ShelfHead_t h = { .magic = SHELF_MAGIC, .size = size, .crc = crc, .id = m->id, .flags = m->flags, .sectors = (uint8_t)n, .ver = m->ver,
	                  .layout = MAP_LAYOUT, .api_major = m->api_major, .api_count = m->api_count };
	const char *why;
	bool there = false;

	if (EXTFLASH_ReadId() != EXTFLASH_ID)
		return "no memory";
	if (!name_of(image, size, &h))
		return "name";
	if (image[m->def - MAP_RUN + MOD_DEF_PTT_STAYS])
		h.flags |= MOD_F_CALL;
	h.check = head_check(&h);
	if ((why = claim()) != 0)
		return why;
	for (unsigned i = 0; i < s_n; i++)
		there = there || s_app[i].id == h.id;
	if (!there && s_n >= SHELF_MAX)
		return "too many apps";
	s = s_n < SHELF_MAX ? room(n) : 0;
	if (!s && there) {                   /* only once the old one is out */
		if ((why = take_out(h.id)) != 0)
			return why;
		there = false;
		s = room(n);
	}
	if (!s)
		return "no room";
	for (uint32_t i = 0; i < n; i++) {
		SYSTEM_WatchdogClear();
		if (EXTFLASH_Erase4K(at(s + i)))
			return "memory erase";
	}
	for (uint32_t o = 0; o < size; o += PAGE) {
		SYSTEM_WatchdogClear();
		if (EXTFLASH_Program(at(s) + PAGE + o, image + o, size - o < PAGE ? size - o : PAGE))
			return "memory write";
	}
	if (EXTFLASH_Program(at(s), (const uint8_t *)&h, sizeof h))
		return "memory write";
	if (there && (why = take_out(h.id)) != 0)
		return why;
	note(&h, s);
	return 0;
}

const char *SHELF_Put(const uint8_t *image, uint32_t size, uint32_t crc)
{
	const char *why;

	MODULES_Evict();
	why = put(image, size, crc);
	MODULES_Reshelve();
	return why;
}

static int rd(uint32_t a, uint8_t *b, uint32_t n) { return FLASH_Read(a, b, n) != FLASH_OK; }

/* One page of the run slot: from the shelf, as stored, checked. */
static bool copy(const ShelfApp_t *a, uint32_t o)
{
	uint8_t back[PAGE] __attribute__((aligned(4)));
	uint32_t n = a->size - o < PAGE ? a->size - o : PAGE, fl = MAP_FL(MAP_RUN) + o;

	EXTFLASH_Read(at(a->sector) + PAGE + o, s_page, n);
	for (; n < PAGE; n++)
		s_page[n] = 0xFF;
	PATCH_Crypt(fl, s_page, PAGE);
	SYSTEM_WatchdogClear();
	return FLASH_Program(fl, s_page, PAGE) == FLASH_OK && FLASH_Read(fl, back, PAGE) == FLASH_OK && same(back, s_page, PAGE);
}

const char *SHELF_Load(const ShelfApp_t *a)
{
	static const PATCH_Port PORT = { .read = rd };
	static char why[22];
	const ModHead_t *h;
	uint32_t crc = 0, len = (a->size + MAP_SECTOR - 1u) & ~(MAP_SECTOR - 1u);

	if (a->api_major != API_MAJOR || a->api_count > API_COUNT)
		return "UPDATE THE SYSTEM";
	if (PATCH_Crc32(0, (const uint8_t *)(uintptr_t)MAP_RUN, a->size) == a->crc)
		return 0;                        /* it is there */
	for (int i = 0; (h = MODULES_Head(i)) != 0; i++) {       /* an app of the main flash from before there was a run slot */
		uint32_t f = (uint32_t)(uintptr_t)h;
		if (f < MAP_RUN + len && MAP_RUN < f + h->units * MAP_UNIT) {
			const char *n = MODULES_Name(h), *d = "DELETE ";
			char *o = why;
			while (*d)
				*o++ = *d++;
			while (*n && o < why + sizeof why - 1u)
				*o++ = *n++;
			*o = 0;
			return why;
		}
	}
	for (uint32_t o = 0; o < a->size; o += PAGE) {
		uint32_t n = a->size - o < PAGE ? a->size - o : PAGE;
		EXTFLASH_Read(at(a->sector) + PAGE + o, s_page, n);
		crc = PATCH_Crc32(crc, s_page, n);
	}
	if (crc != a->crc)
		return "APP IS DAMAGED";
	if (PATCH_MapWrong(&PORT))
		return "FLASH MAP";
	for (unsigned t = 0; t < 3u; t++) {
		bool ok = true;
		for (uint32_t o = 0; ok && o < len; o += MAP_SECTOR) {
			SYSTEM_WatchdogClear();
			ok = FLASH_Erase4K(MAP_FL(MAP_RUN) + o) == FLASH_OK;
		}
		for (uint32_t o = PAGE; ok && o < a->size; o += PAGE)
			ok = copy(a, o);
		ok = ok && copy(a, 0);           /* the header last */
		FLASH_DropCache(MAP_RUN, MAP_RUN_LEN);
		if (ok && PATCH_Crc32(0, (const uint8_t *)(uintptr_t)MAP_RUN, a->size) == a->crc)
			return 0;
		FLASH_Unprotect();
	}
	return "FLASH WRITE";
}
#else
void              SHELF_Init(void) {}
const ShelfApp_t *SHELF_App(int i) { (void)i; return 0; }
uint32_t          SHELF_Free(void) { return 0; }
bool              SHELF_Fits(const uint8_t *image, uint32_t size) { (void)image; (void)size; return false; }
const char       *SHELF_Put(const uint8_t *image, uint32_t size, uint32_t crc) { (void)image; (void)size; (void)crc; return "not in this build"; }
const char       *SHELF_Remove(uint8_t id) { (void)id; return "not in this build"; }
const char       *SHELF_Load(const ShelfApp_t *a) { (void)a; return "NOT IN THIS BUILD"; }
#endif
