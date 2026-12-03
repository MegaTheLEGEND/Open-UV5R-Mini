/* Open-UV5R-Mini: the apps there are. See module/loader.h. */
#include "module/loader.h"
#include "module/modules.h"
#include "module/shelf.h"

/* shelf: an app of the external flash. def is then its stand-in, and the real one while it is in the run slot */
static struct { const AppDef_t *def; const ModHead_t *head; const ShelfApp_t *shelf; uint8_t id, flags; } s_app[MODULES_MAX];
static uint8_t s_n;

static void add(const AppDef_t *def, const ModHead_t *head, uint8_t id, uint8_t flags)
{
	uint8_t i;

	if (s_n >= MODULES_MAX)
		return;
	for (i = s_n; i && s_app[i - 1u].id > id; i--)   /* by id: the menu's order */
		s_app[i] = s_app[i - 1u];
	s_app[i].def = def;
	s_app[i].head = head;
	s_app[i].shelf = 0;
	s_app[i].id = id;
	s_app[i].flags = flags;
	s_n++;
}

#ifdef SPLIT_IMAGE
bool MODULES_Good(const ModHead_t *h)
{
	uint32_t at = (uint32_t)(uintptr_t)h;

	return h->magic == MOD_MAGIC && h->layout == MAP_LAYOUT && h->api_major == API_MAJOR && h->api_count <= API_COUNT
	       && (h->units == 1u || (h->units && !(h->units & 1u) && !(at & (MAP_SECTOR - 1u))))
	       && h->size >= sizeof *h && h->size <= h->units * MAP_UNIT
	       && (at + h->units * MAP_UNIT <= MAP_MODULES_END                 /* or the big run slot's (module/shelf.h) */
	           || (at == MAP_BIG && (h->flags & MOD_F_RUN) && h->units * MAP_UNIT <= MAP_BIG_LEN))
	       && h->def > at && h->def < at + h->size
	       && h->data_start >= MOD_RAM && h->data_end >= h->data_start && h->bss_end >= h->data_end
	       && h->bss_end <= MOD_RAM_END && h->data_load >= at && h->data_load + (h->data_end - h->data_start) <= at + h->size;
}

static void ram_init(const ModHead_t *h)
{
	const uint8_t *from = (const uint8_t *)(uintptr_t)h->data_load;
	uint8_t *p = (uint8_t *)(uintptr_t)h->data_start, *d = (uint8_t *)(uintptr_t)h->data_end;

	while (p < d)
		*p++ = *from++;
	for (d = (uint8_t *)(uintptr_t)h->bss_end; p < d; )
		*p++ = 0;
}

void MODULES_Init(void)
{
	s_n = 0;
#if APP_FM_ENABLE
	add(&APP_FM, 0, 0, 0);
#endif
	for (uint32_t a = MAP_MODULES; a < MAP_MODULES_END; a += MAP_UNIT) {
		const ModHead_t *h = (const ModHead_t *)(uintptr_t)a;
		if (!MODULES_Good(h))
			continue;
		if (h->flags & MOD_F_RUN) {          /* what was in the run slot */
			a += (h->units - 1u) * MAP_UNIT;
			continue;
		}
		add((const AppDef_t *)(uintptr_t)h->def, h, h->id, h->flags);
		if (!(h->flags & MOD_F_SHARED))
			ram_init(h);
		a += (h->units - 1u) * MAP_UNIT;
	}
}

void MODULES_Open(const AppDef_t *def)
{
	for (uint8_t i = 0; i < s_n; i++)
		if (s_app[i].def == def && s_app[i].head && (s_app[i].flags & MOD_F_SHARED))
			ram_init(s_app[i].head);
}
#else
/* everything in one image (the Bluetooth edition inside JieLi's SDK) */
bool MODULES_Good(const ModHead_t *h) { (void)h; return false; }
void MODULES_Open(const AppDef_t *def) { (void)def; }

void MODULES_Init(void)
{
	s_n = 0;
#if APP_FM_ENABLE
	add(&APP_FM, 0, 0, 0);
#endif
#if APP_WEATHER_ENABLE
	add(&APP_WEATHER, 0, MOD_WEATHER, 0);
#endif
#if APP_HEARD_ENABLE
	add(&APP_HEARD, 0, MOD_HEARD, 0);
#endif
#if APP_SPECTRUM_ENABLE
	add(&APP_SPECTRUM, 0, MOD_SPECTRUM, 0);
#endif
#if APP_METER_ENABLE
	add(&APP_METER, 0, MOD_METER, 0);
#endif
#if APP_CHANNELS_ENABLE
	add(&APP_CHANNELS, 0, MOD_CHANNELS, 0);
#endif
#if APP_APRS_ENABLE
	add(&APP_APRS, 0, MOD_APRS, 0);
#endif
#if APP_SUBGHZ_ENABLE
	add(&APP_SUBGHZ, 0, MOD_SUBGHZ, 0);
#endif
#if APP_MORSE_ENABLE
	add(&APP_MORSE, 0, MOD_MORSE, 0);
#endif
#if APP_FCOPY_ENABLE
	add(&APP_FCOPY, 0, MOD_FCOPY, 0);
#endif
#if APP_SNAKE_ENABLE
	add(&APP_SNAKE, 0, MOD_SNAKE, 0);
#endif
#if APP_WATERFALL_ENABLE
	add(&APP_WATERFALL, 0, MOD_WATERFALL, 0);
#endif
#if APP_FREQLIST_ENABLE
	add(&APP_FREQLIST, 0, MOD_FREQLIST, 0);
#endif
#if APP_MARINE_ENABLE
	add(&APP_MARINE, 0, MOD_MARINE, 0);
#endif
#if APP_TIMER_ENABLE
	add(&APP_TIMER, 0, MOD_TIMER, 0);
#endif
#if APP_HAMREF_ENABLE
	add(&APP_HAMREF, 0, MOD_HAMREF, 0);
#endif
#if APP_TEXT_ENABLE
	add(&APP_TEXT, 0, MOD_TEXT, 0);
#endif
#if APP_BTSCAN_ENABLE
	add(&APP_BTSCAN, 0, MOD_BTSCAN, MOD_F_BT);
#endif
#if APP_BTBEACON_ENABLE
	add(&APP_BTBEACON, 0, MOD_BTBEACON, MOD_F_BT);
#endif
#if APP_FINDHUB_ENABLE
	add(&APP_FINDHUB, 0, MOD_FINDHUB, MOD_F_BT);
#endif
#if APP_BTSERIAL_ENABLE
	add(&APP_BTSERIAL, 0, MOD_BTSERIAL, MOD_F_BT);
#endif
#if APP_BTCHIRP_ENABLE
	add(&APP_BTCHIRP, 0, MOD_BTCHIRP, MOD_F_BT);
#endif
#if APP_BTINFO_ENABLE
	add(&APP_BTINFO, 0, MOD_BTINFO, MOD_F_BT);
#endif
#if APP_SYSINFO_ENABLE
	add(&APP_SYSINFO, 0, MOD_SYSINFO, MOD_F_HIDDEN);
#endif
}
#endif

/* the index of the i-th app shown under APPS (bt false) or BLUETOOTH */
static int nth(bool bt, int i)
{
	for (int k = 0; k < s_n; k++)
		if (!(s_app[k].flags & MOD_F_HIDDEN) && !!(s_app[k].flags & MOD_F_BT) == bt && i-- == 0)
			return k;
	return -1;
}

int MODULES_Count(bool bt)
{
	int n = 0;

	while (nth(bt, n) >= 0)
		n++;
	return n;
}

const AppDef_t *MODULES_At(bool bt, int i)
{
	int k = nth(bt, i);

	return k < 0 ? 0 : s_app[k].def;
}

const AppDef_t *MODULES_Find(uint8_t id)
{
	for (uint8_t i = 0; i < s_n; i++)
		if (s_app[i].id == id && (id || !s_app[i].head))
			return s_app[i].def;
	return 0;
}

uint8_t MODULES_Id(const AppDef_t *def)
{
	for (uint8_t i = 0; i < s_n; i++)
		if (s_app[i].def == def)
			return s_app[i].id;
	return 0;
}

const char *MODULES_Name(const ModHead_t *h)     /* the AppDef_t's first field */
{
	return (const char *)(uintptr_t)*(const uint32_t *)(uintptr_t)h->def;
}

const ModHead_t *MODULES_HeadOf(const AppDef_t *def)
{
	for (uint8_t i = 0; i < s_n; i++)
		if (s_app[i].def == def)
			return s_app[i].head;
	return 0;
}

void MODULES_Drop(const ModHead_t *h)
{
	for (uint8_t i = 0; i < s_n; i++)
		if (h && s_app[i].head == h) {
			APP_BackgroundEnd();
			for (s_n--; i < s_n; i++)
				s_app[i] = s_app[i + 1u];
			return;
		}
}

const ModHead_t *MODULES_Head(int i)
{
	int n = 0;

	for (uint8_t k = 0; k < s_n; k++)
		if (s_app[k].head && !s_app[k].shelf && n++ == i)
			return s_app[k].head;
	return 0;
}

/* ------------------------------------------------------------------ the shelf's */
static void leave_slot(uint8_t i)
{
	APP_Evicted(s_app[i].def);
	s_app[i].def = (const AppDef_t *)(const void *)s_app[i].shelf;
	s_app[i].head = 0;
}

void MODULES_Evict(void)
{
	for (uint8_t i = 0; i < s_n; i++)
		if (s_app[i].shelf && s_app[i].head)
			leave_slot(i);
}

void MODULES_Reshelve(void)
{
	uint8_t n = 0;

	for (uint8_t i = 0; i < s_n; i++)
		if (!s_app[i].shelf)
			s_app[n++] = s_app[i];
	s_n = n;
	for (int k = 0; SHELF_App(k); k++) {
		const ShelfApp_t *x = SHELF_App(k);
		if (MODULES_Find(x->id) || s_n >= MODULES_MAX)   /* the main flash has it too: that one */
			continue;
		add((const AppDef_t *)(const void *)x, 0, x->id, x->flags);
		for (uint8_t i = 0; i < s_n; i++)
			if (s_app[i].def == (const AppDef_t *)(const void *)x)
				s_app[i].shelf = x;
	}
}

const AppDef_t *MODULES_Ready(const AppDef_t *def, const char **why)
{
	const ModHead_t *h;

	*why = 0;
	for (uint8_t i = 0; i < s_n; i++)
		if (s_app[i].def == def && s_app[i].shelf && !s_app[i].head) {
			h = (const ModHead_t *)(uintptr_t)SHELF_SlotOf(s_app[i].shelf);
			/* only what is in the slot it needs: an app in the other one (BITCHAT in the big slot, going on in the
			 * background) stays (Sean, 2026-12-03: since the apps moved out of the system, opening SNAKE ended it) */
			for (uint8_t k = 0; k < s_n; k++)
				if (s_app[k].shelf && s_app[k].head && SHELF_SlotOf(s_app[k].shelf) == (uint32_t)(uintptr_t)h)
					leave_slot(k);
			if ((*why = SHELF_Load(s_app[i].shelf)) != 0)
				return 0;
			if (!MODULES_Good(h) || !(h->flags & MOD_F_RUN)) {
				*why = "APP IS DAMAGED";
				return 0;
			}
			s_app[i].head = h;
			return s_app[i].def = (const AppDef_t *)(uintptr_t)h->def;
		}
	return def;
}

bool MODULES_Row(int i, ModRow_t *r)
{
	if (i < 0)
		return false;
	for (uint8_t k = 0; k < s_n; k++)
		if ((s_app[k].shelf || s_app[k].head) && i-- == 0) {
			const ShelfApp_t *x = s_app[k].shelf;
			r->def = s_app[k].def;
			r->name = s_app[k].def->name;
			r->id = s_app[k].id;
			r->flags = s_app[k].flags;
			r->ver = x ? x->ver : s_app[k].head->ver;
			r->size = x ? x->size : (uint16_t)s_app[k].head->size;
			r->shelf = x != 0;
			return true;
		}
	return false;
}

void MODULES_ModeNames(uint8_t id, char out[20])
{
	out[0] = 0;
	for (uint8_t k = 0; k < s_n; k++)
		if (s_app[k].id == id && (s_app[k].shelf || s_app[k].head)) {
			if (s_app[k].shelf)
				SHELF_ReadHead(s_app[k].shelf, (uint32_t)__builtin_offsetof(ModHead_t, modes), out, 20u);
			else
				for (unsigned i = 0; i < 20u; i++)
					out[i] = s_app[k].head->modes[i];
			break;
		}
	out[18] = out[19] = 0;
}

bool MODULES_RowOf(const AppDef_t *def, ModRow_t *r)
{
	for (int i = 0; MODULES_Row(i, r); i++)
		if (r->def == def)
			return true;
	return false;
}
