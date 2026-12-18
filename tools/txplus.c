/* TX POWER+ for Open-UV5R-Mini. External app, separate storage from TX POWER. */
#include "app/userapp.h"
#define APP_VERSION "1.2"
#define APP_SYSTEM "1.0.26"
#define APP_NEEDS "SYS_Feature"
#define APP_WARN "Requires TX POWER+ firmware support. Target labels require measurement. Restart restores channel power."

#define TXGAIN_ID 0xD518u
#define TAG 0x47503131u
#define COUNT 25
typedef struct {
	uint16_t size, rev;
	uint32_t (*info)(uint32_t *active);
	bool (*apply)(uint32_t point, unsigned setting);
} TxPowerApi;

/* Store as bytes to fit 25 points without target-specific padding. */
typedef struct { uint8_t id[4], lo[3], hi[3]; } Record;
static Record records[COUNT];
static const TxPowerApi *api;
static const StorageFeature_t *store;
static const char *msg;
static uint32_t point, active;
static unsigned limit, choice, value, slot, field;
static bool redraw, edit;
static const char *const labels[] = {"100 mW", "500 mW", "2.5 W"};
static const unsigned shifts[] = {0, 11, 8};

static uint32_t current(void)
{
	return (gVfo.tx_freq ? gVfo.tx_freq : gVfo.freq) | (gVfo.power ? 0x80000000u : 0);
}

static uint32_t identity(const Record *r)
{
	uint32_t id = 0;
	for (unsigned i = 0; i < 4; i++)
		id |= (uint32_t)r->id[i] << (8*i);
	return id;
}

static unsigned part(unsigned x, unsigned i)
{
	return (x >> shifts[i]) & (i ? 7u : 255u);
}

static bool valid(unsigned x)
{
	return x < 0x4000u && part(x,0) && part(x,0) <= part(limit,0) &&
	       part(x,1) <= part(limit,1) && part(x,2) <= part(limit,2);
}

static unsigned saved(unsigned i)
{
	if (slot == COUNT || i >= 3 || identity(records + slot) != point)
		return 0;
	unsigned x = records[slot].lo[i] | (unsigned)records[slot].hi[i] << 8;
	return valid(x) ? x : 0;
}

static void enter(void)
{
	redraw = true;
	edit = false;
	choice = field = 0;
	api = SYS_Feature(TXGAIN_ID, 1);
	if (!api || api->size != sizeof *api || api->rev != 1 || !api->info || !api->apply) {
		api = NULL;
		return;
	}
	store = SYS_Feature(SYS_FEATURE_STORE, APPDATA_FEATURE_REV);
	if (!store || store->size < sizeof *store || !store->load || !store->save)
		store = NULL;
	if (!store || store->load(TAG, records, sizeof records) != sizeof records)
		memset(records, 0, sizeof records);
	point = current();
	limit = api->info(&active);
	slot = COUNT;
	for (unsigned i = 0; i < COUNT; i++) {
		uint32_t id = identity(records + i);
		if (id == point) {
			slot = i;
			break;
		}
		if (!id && slot == COUNT)
			slot = i;
	}
	for (unsigned i = 0; i < 3; i++)
		if (active && saved(i) == active) {
			choice = i;
			break;
		}
	msg = limit ? "TARGETS NEED METER" : "NO VALID CALIB";
}

static void leave(void) {}

static void apply(unsigned x)
{
	bool ok = api->apply(x ? point : 0, x);
	api->info(&active);
	msg = !ok || active != x ? "CHANGE REFUSED" : x ? "ACTIVE UNTIL REBOOT" : "CHANNEL RESTORED";
}

static void save(void)
{
	if (!valid(value) || active != value) {
		msg = "MENU APPLY FIRST";
		return;
	}
	if (!store || slot == COUNT) {
		msg = store ? "MEMORY FULL" : "NO APP STORAGE";
		return;
	}
	Record *r = records + slot;
	Record old = *r;
	for (unsigned i = 0; i < 4; i++)
		r->id[i] = (uint8_t)(point >> (8*i));
	r->lo[choice] = (uint8_t)value;
	r->hi[choice] = (uint8_t)(value >> 8);
	if (store->save(TAG, records, sizeof records) != sizeof records) {
		*r = old;
		msg = "RETRY AFTER 5 S";
	} else {
		msg = "SAVED";
		edit = false;
	}
}

static void adjust(int step)
{
	int n = (int)part(value,field) + step;
	int max = (int)part(limit,field);
	int min = field ? 0 : 1;
	unsigned mask = (field ? 7u : 255u) << shifts[field];
	unsigned v = (unsigned)(n < min ? min : n > max ? max : n);
	value = (value & ~mask) | (v << shifts[field]);
	msg = value == active ? "ACTIVE" : "MENU TO APPLY";
}

static AppsResult_t key(KEY_Code_t k)
{
	redraw = true;
	if (k == KEY_ACT_EXIT) {
		if (!edit)
			return APPS_EXIT;
		edit = false;
		msg = "ACTIVE UNCHANGED";
		return APPS_STAY;
	}
	if (!api)
		return APPS_STAY;
	int d = KEY_Digit(k);
	if (!edit && d == 4) {
		apply(0);
		return APPS_STAY;
	}
	if (point != current() || limit != api->info(&active)) {
		msg = "REOPEN APP";
		return APPS_STAY;
	}
	if (!limit) {
		msg = "NO VALID CALIB";
		return APPS_STAY;
	}
	if (!edit) {
		if (d >= 1 && d <= 3) {
			choice = (unsigned)d - 1;
			unsigned x = saved(choice);
			if (x)
				apply(x);
			else
				msg = "EMPTY - 5 TO CAL";
		} else if (d == 5) {
			edit = true;
			field = 0;
			value = valid(active) ? active : saved(choice);
			if (!value)
				value = (limit & 0x3F00u) | 1u;
			msg = value == active ? "CURRENT SETTING" : "MENU TO APPLY";
		}
	} else if (d >= 1 && d <= 3)
		field = (unsigned)d - 1;
	else if (k == KEY_ACT_UP || k == KEY_ACT_DOWN)
		adjust(k == KEY_ACT_UP ? 1 : -1);
	else if (!field && (d == 7 || d == 9))
		adjust(d == 7 ? -10 : 10);
	else if (k == KEY_ACT_MENU && valid(value))
		apply(value);
	else if (d == 0)
		save();
	return APPS_STAY;
}

static void summary(char *b, unsigned x)
{
	char *p = PutInt(Put(b,"B"),part(x,0));
	p = PutInt(Put(p," G1 "),part(x,1));
	PutInt(Put(p," G2 "),part(x,2));
}

static AppsResult_t tick(bool full)
{
	if (!redraw && !full)
		return APPS_STAY;
	redraw = false;
	Clear(edit ? "CALIBRATE" : "TX POWER+", APP_VERSION);
	if (!api) {
		Print(2, "TX POWER+ API MISSING", COLOR_WARN);
		Print(9, "EXIT BACK", COLOR_DIM);
		return APPS_STAY;
	}
	char b[30];
	unsigned f = point & 0x7fffffffu;
	char *p = PutInt(Put(b,"TX "), f / 100000u);
	*p++ = '.';
	for (unsigned div = 10000; div; div /= 10)
		*p++ = '0' + f / div % 10;
	Put(p, point >> 31 ? " LOW" : " HIGH");
	Print(0, b, COLOR_DIM);
	summary(b,active);
	Print(1, active == 0xFFFF ? "OTHER POINT: TX OFF" : active ? b : "ACTIVE: CHANNEL", COLOR_ACCENT);
	if (!edit) {
		for (unsigned i = 0; i < 3; i++) {
			unsigned x = saved(i);
			p = PutInt(Put(b,choice == i ? ">" : " "),i+1);
			p = Put(Put(p," "),labels[i]);
			Put(p,!x ? "   EMPTY" : x == active ? "   ACTIVE" : "   SAVED");
			Print(3+i,b,choice == i ? COLOR_ACCENT : COLOR_TEXT);
		}
		Print(6, point >> 31 ? " 4 CHANNEL LOW" : " 4 MAX HIGH", COLOR_TEXT);
		Print(7, " 5 CALIBRATE TARGET", COLOR_DIM);
		Print(9, "1-4 SELECT  EXIT BACK", COLOR_DIM);
	} else {
		Print(2,labels[choice],COLOR_TEXT);
		for (unsigned i = 0; i < 3; i++) {
			p = PutInt(Put(b,i == field ? ">" : " "),i+1);
			p = PutInt(Put(p,!i ? " BIAS   " : i == 1 ? " GAIN 1 " : " GAIN 2 "),part(value,i));
			PutInt(Put(p," / "),part(limit,i));
			Print(3+i,b,i == field ? COLOR_ACCENT : COLOR_TEXT);
		}
		Print(6,"UP/DN   7/9 BIAS 10",COLOR_DIM);
		Print(7,"MENU TEST   0 SAVE",COLOR_DIM);
		Print(9,"EXIT BACK",COLOR_DIM);
	}
	Print(8,msg,COLOR_WARN);
	return APPS_STAY;
}

USER_APP("TX POWER+", enter, key, tick, leave, "1-3 LOAD TARGET\n4 CHANNEL POWER\n5 CALIBRATE\n1 BIAS 2 G1 3 G2\nMENU APPLY 0 SAVE\nRESET AT REBOOT");
