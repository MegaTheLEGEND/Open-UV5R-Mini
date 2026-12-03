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
/* The list, in two parts: the first 32 where there was room for them in RAM2, the rest in the main RAM (1.0.18: 64 apps;
 * neither has room for all of them) */
#define SHELF_LO 32
static ShelfApp_t s_lo[SHELF_LO] __attribute__((section(".ram2.shelf")));
static ShelfApp_t s_hi[SHELF_MAX - SHELF_LO];
static ShelfApp_t *app(uint32_t i) { return i < SHELF_LO ? &s_lo[i] : &s_hi[i - SHELF_LO]; }
static uint8_t    s_n;
static uint8_t    s_page[PAGE] __attribute__((aligned(4), section(".ram2.shelf")));
static const char MARK[16] = "UV5R-MINI APPS1";

static uint32_t at(uint32_t sector) { return EXTFLASH_APPS_LO + sector * MAP_SECTOR; }

void SHELF_ReadHead(const ShelfApp_t *a, uint32_t off, void *to, uint32_t n)
{
	EXTFLASH_Read(at(a->sector) + PAGE + off, to, n);
}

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
	return h->magic == SHELF_MAGIC && h->check == head_check(h) && h->size >= sizeof(ModHead_t) && h->size <= MAP_BIG_LEN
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
	ShelfApp_t *a = &(*app(s_n++));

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
			twice = twice || (*app(i)).id == h->id;
		if (!twice)
			note(h, s);
		s += h->sectors - 1u;
	}
}

const ShelfApp_t *SHELF_App(int i) { return i >= 0 && i < s_n ? &(*app(i)) : 0; }

/* the first place of so many free sectors; 0: none */
static uint32_t room(uint32_t n)
{
	uint32_t from = 1;

	for (uint32_t s = 1; s <= SHELF_SECTORS; s++) {
		for (unsigned i = 0; i < s_n; i++)
			if (s >= (*app(i)).sector && s < (uint32_t)(*app(i)).sector + (*app(i)).sectors) {
				s = (*app(i)).sector + (*app(i)).sectors - 1u;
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
		n -= (*app(i)).sectors;
	return n;
}

uint32_t SHELF_Slot(uint32_t size) { return size > MAP_RUN_LEN ? MAP_BIG : MAP_RUN; }

/* where a module was linked for: the big slot when its AppDef_t is there */
static uint32_t slot_of(const ModHead_t *m, uint32_t size)
{
	return m->def >= MAP_BIG && m->def < MAP_BIG + MAP_BIG_LEN ? MAP_BIG : SHELF_Slot(size);
}

uint32_t SHELF_SlotOf(const ShelfApp_t *a) { return a->flags & MOD_F_BIG ? MAP_BIG : SHELF_Slot(a->size); }

static bool fits(const ModHead_t *h, uint32_t size)
{
	uint32_t r = slot_of(h, size);

	return size >= sizeof *h && size <= MAP_BIG_LEN && h->magic == MOD_MAGIC && h->layout == MAP_LAYOUT && h->size == size
	       && (h->flags & (MOD_F_RUN | MOD_F_SHARED)) == (MOD_F_RUN | MOD_F_SHARED) && !(h->def & 3u)
	       && h->def > r && h->def < r + size && r + size - h->def >= MOD_DEF_LEN
	       && h->data_start >= MOD_RAM && h->data_end >= h->data_start && h->bss_end >= h->data_end
	       && h->bss_end <= MOD_RAM + MOD_RAM_SHARED && h->data_load >= r && h->data_load <= r + size
	       && h->data_end - h->data_start <= r + size - h->data_load;
}

bool SHELF_Fits(const uint8_t *image, uint32_t size) { return size >= sizeof(ModHead_t) && fits((const ModHead_t *)(const void *)image, size); }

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
		if ((*app(i)).id == id) {
			if (EXTFLASH_Erase4K(at((*app(i)).sector)))
				return "memory erase";
			for (s_n--; i < s_n; i++) {
				(*app(i)) = (*app(i + 1u));
				(*app(i)).name = (*app(i)).text;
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

/* the app's name, 1 to 12 characters, into h; the image in RAM, or (image 0) in the external flash at sector s */
static uint32_t s_from;

static void bytes(const uint8_t *image, uint32_t o, uint8_t *b, uint32_t n)
{
	if (image)
		while (n--)
			*b++ = image[o++];
	else
		EXTFLASH_Read(at(s_from) + PAGE + o, b, n);
}

static bool name_of(const uint8_t *image, const ModHead_t *m, uint32_t size, ShelfHead_t *h)
{
	uint32_t r = slot_of(m, size), p;
	uint8_t w[4], t[13];

	bytes(image, m->def - r, w, 4);
	p = ((uint32_t)w[0] | (uint32_t)w[1] << 8 | (uint32_t)w[2] << 16 | (uint32_t)w[3] << 24) - r;
	if (p >= size)
		return false;
	bytes(image, p, t, size - p < 13u ? size - p : 13u);
	for (unsigned i = 0; i < 13u && size - p > i; i++) {
		char c = (char)t[i];
		if (!c)
			return i > 0;
		if (i == 12u || c < ' ' || c > '~')
			break;
		h->name[i] = c;
	}
	return false;
}

/* its head, from the module's (image: as name_of) */
static const char *head_of(const uint8_t *image, const ModHead_t *m, uint32_t size, uint32_t crc, ShelfHead_t *h)
{
	uint8_t stays;

	*h = (ShelfHead_t){ .magic = SHELF_MAGIC, .size = size, .crc = crc, .id = m->id, .flags = m->flags,
	                    .sectors = (uint8_t)((size + PAGE + MAP_SECTOR - 1u) / MAP_SECTOR), .ver = m->ver,
	                    .layout = MAP_LAYOUT, .api_major = m->api_major, .api_count = m->api_count };
	if (!name_of(image, m, size, h))
		return "name";
	bytes(image, m->def - slot_of(m, size) + MOD_DEF_PTT_STAYS, &stays, 1);
	if (stays)
		h->flags |= MOD_F_CALL;
	if (slot_of(m, size) == MAP_BIG)
		h->flags |= MOD_F_BIG;
	h->check = head_check(h);
	return 0;
}

static const char *put(const uint8_t *image, uint32_t size, uint32_t crc)
{
	const ModHead_t *m = (const ModHead_t *)(const void *)image;
	uint32_t n = (size + PAGE + MAP_SECTOR - 1u) / MAP_SECTOR, s;
	ShelfHead_t h;
	const char *why;
	bool there = false;

	if (EXTFLASH_ReadId() != EXTFLASH_ID)
		return "no memory";
	if ((why = head_of(image, m, size, crc, &h)) != 0)
		return why;
	if ((why = claim()) != 0)
		return why;
	for (unsigned i = 0; i < s_n; i++)
		there = there || (*app(i)).id == h.id;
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

/* ------------------------------------------------------------------ one bigger than the RAM, a page at a time */
static uint32_t s_big;                   /* its size while it comes; s_from: its first sector */

const char *SHELF_Begin(uint32_t size)
{
	uint32_t n = (size + PAGE + MAP_SECTOR - 1u) / MAP_SECTOR;
	const char *why;

	s_big = 0;
	if (size < sizeof(ModHead_t) || size > MAP_BIG_LEN)
		return "no room";
	if (EXTFLASH_ReadId() != EXTFLASH_ID)
		return "no memory";
	if ((why = claim()) != 0)
		return why;
	if ((s_from = room(n)) == 0)         /* beside the one it replaces, if any: that goes only once this is whole */
		return "no room";
	for (uint32_t i = 0; i < n; i++) {
		SYSTEM_WatchdogClear();
		if (EXTFLASH_Erase4K(at(s_from + i)))
			return "memory erase";
	}
	s_big = size;
	return 0;
}

const char *SHELF_Page(uint32_t off, const uint8_t *p, uint32_t n)
{
	if (!s_big || (off & (PAGE - 1u)) || !n || n > PAGE || off + n > s_big)
		return "not in order";
	SYSTEM_WatchdogClear();
	return EXTFLASH_Program(at(s_from) + PAGE + off, p, n) ? "memory write" : 0;
}

static const char *end(uint32_t crc, bool (*ok)(const ModHead_t *h))
{
	ModHead_t m;
	ShelfHead_t h;
	uint32_t size = s_big, c = 0;
	const char *why;
	bool there = false;

	for (uint32_t o = 0; o < size; o += PAGE) {   /* as it is there, not as it came */
		uint32_t n = size - o < PAGE ? size - o : PAGE;
		EXTFLASH_Read(at(s_from) + PAGE + o, s_page, n);
		c = PATCH_Crc32(c, s_page, n);
		SYSTEM_WatchdogClear();
	}
	if (c != crc)
		return "crc";
	EXTFLASH_Read(at(s_from) + PAGE, (uint8_t *)&m, sizeof m);
	if (!fits(&m, size) || slot_of(&m, size) != MAP_BIG || !ok(&m))
		return "not for this system";
	if ((why = head_of(0, &m, size, crc, &h)) != 0)
		return why;
	for (unsigned i = 0; i < s_n; i++)
		there = there || (*app(i)).id == h.id;
	if (!there && s_n >= SHELF_MAX)
		return "too many apps";
	if (EXTFLASH_Program(at(s_from), (const uint8_t *)&h, sizeof h))
		return "memory write";
	if (there && (why = take_out(h.id)) != 0)
		return why;
	note(&h, s_from);
	return 0;
}

const char *SHELF_End(uint32_t crc, bool (*ok)(const ModHead_t *h))
{
	const char *why;

	if (!s_big)
		return "not in order";
	MODULES_Evict();
	why = end(crc, ok);
	MODULES_Reshelve();
	s_big = 0;
	return why;
}

/* ------------------------------------------------------------------ into a run slot */
static int rd(uint32_t a, uint8_t *b, uint32_t n) { return FLASH_Read(a, b, n) != FLASH_OK; }

/* The stage is the big slot's but while a system patch waits in it, or is under way (the core's copier, patch/patch.c): its
 * journal has a head and neither DONE nor GIVE UP is marked. */
static bool stage_free(void)
{
	PatchHead_t j;
	uint8_t d[2];

	if (FLASH_Read(MAP_FL(MAP_JOURNAL), (uint8_t *)&j, sizeof j) != FLASH_OK)
		return false;
	if (j.magic != PATCH_MAGIC)
		return true;
	if (FLASH_Read(MAP_FL(MAP_JOURNAL) + PATCH_J_DONE, d, 2) != FLASH_OK)
		return false;
	_Static_assert(PATCH_J_GIVEUP == PATCH_J_DONE + 1u, "journal");
	return d[0] != 0xFFu || d[1] != 0xFFu;
}

/* One page of a run slot (r): from the shelf, as stored, checked. */
static bool copy(const ShelfApp_t *a, uint32_t o, uint32_t r)
{
	uint8_t back[PAGE] __attribute__((aligned(4)));
	uint32_t n = a->size - o < PAGE ? a->size - o : PAGE, fl = MAP_FL(r) + o;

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
	uint32_t crc = 0, len = (a->size + MAP_SECTOR - 1u) & ~(MAP_SECTOR - 1u), r = SHELF_SlotOf(a);

	if (a->api_major != API_MAJOR || a->api_count > API_COUNT)
		return "UPDATE THE SYSTEM";
	if (r == MAP_BIG && !stage_free())
		return "UPDATE WAITING";
	if (PATCH_Crc32(0, (const uint8_t *)(uintptr_t)r, a->size) == a->crc)
		return 0;                        /* it is there */
	for (int i = 0; r == MAP_RUN && (h = MODULES_Head(i)) != 0; i++) {   /* an app of the main flash from before there was a run slot */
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
			ok = FLASH_Erase4K(MAP_FL(r) + o) == FLASH_OK;
		}
		for (uint32_t o = PAGE; ok && o < a->size; o += PAGE)
			ok = copy(a, o, r);
		ok = ok && copy(a, 0, r);        /* the header last */
		FLASH_DropCache(r, r == MAP_BIG ? MAP_BIG_LEN : MAP_RUN_LEN);
		if (ok && PATCH_Crc32(0, (const uint8_t *)(uintptr_t)r, a->size) == a->crc)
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
uint32_t          SHELF_Slot(uint32_t size) { (void)size; return MAP_RUN; }
uint32_t          SHELF_SlotOf(const ShelfApp_t *a) { (void)a; return MAP_RUN; }
const char       *SHELF_Begin(uint32_t size) { (void)size; return "not in this build"; }
const char       *SHELF_Page(uint32_t off, const uint8_t *p, uint32_t n) { (void)off; (void)p; (void)n; return "not in this build"; }
const char       *SHELF_End(uint32_t crc, bool (*ok)(const ModHead_t *h)) { (void)crc; (void)ok; return "not in this build"; }
const char       *SHELF_Put(const uint8_t *image, uint32_t size, uint32_t crc) { (void)image; (void)size; (void)crc; return "not in this build"; }
const char       *SHELF_Remove(uint8_t id) { (void)id; return "not in this build"; }
const char       *SHELF_Load(const ShelfApp_t *a) { (void)a; return "NOT IN THIS BUILD"; }
#endif
