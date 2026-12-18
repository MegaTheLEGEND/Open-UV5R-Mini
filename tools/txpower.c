/* TX POWER. Build as an external app against Open v1.0.25. */
#include "app/userapp.h"
#define APP_VERSION "1.0"
#define APP_SYSTEM "1.0.25"
#define APP_NEEDS "SYS_Feature"
#define APP_WARN "Requires the TX POWER system patch. Targets require a meter. Restart restores normal power."

typedef struct {
	uint16_t size, rev;
	uint32_t (*info)(uint32_t *active);
	bool (*apply)(uint32_t point, unsigned bias);
} TxPowerApi;
#define TXPOWER_ID 0xD517u

#define TAG 0x50575231u
#define COUNT 30
typedef struct {
	uint32_t point;
	uint8_t bias[3], ceiling;
} Record;
static Record records[COUNT];
static const TxPowerApi *api;
static const StorageFeature_t *store;
static const char *msg;
static uint32_t point, active;
static unsigned limit, choice, value, slot;
static bool redraw;

static uint32_t current(void)
{
	return (gVfo.tx_freq ? gVfo.tx_freq : gVfo.freq) | (gVfo.power ? 0x80000000u : 0);
}

static unsigned saved(void)
{
	if (slot == COUNT || choice >= 3 || records[slot].point != point ||
	    records[slot].ceiling != limit)
		return 0;
	unsigned v = records[slot].bias[choice];
	return v <= limit ? v : 0;
}

static void select_target(unsigned index)
{
	choice = index;
	value = saved();
	msg = value ? "SAVED VALUE" : choice == 3 ? "RESTORE CHANNEL" : "SET BIAS FIRST";
	if (!value && choice < 3 && active && active <= limit) {
		value = active;
		msg = "CURRENT BIAS";
	}
	redraw = true;
}

static void enter(void)
{
	redraw = true;
	api = SYS_Feature(TXPOWER_ID, 1);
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
		if (records[i].point == point) {
			slot = i;
			break;
		}
		if (!records[i].point && slot == COUNT)
			slot = i;
	}
	select_target(0);
	for (unsigned i = 0; i < 3 && active; i++)
		if (slot < COUNT && records[slot].bias[i] == active)
			select_target(i);
}

static void leave(void) {}

static AppsResult_t key(KEY_Code_t k)
{
	if (k == KEY_ACT_EXIT)
		return APPS_EXIT;
	if (!api)
		return APPS_STAY;
	redraw = true;
	int d = KEY_Digit(k);
	if (d >= 1 && d <= 4)
		select_target((unsigned)d - 1);
	else if (k == KEY_ACT_MENU && choice == 3) {
		msg = api->apply(0, 0) ? "CHANNEL RESTORED" : "BUSY";
		api->info(&active);
	} else if (current() != point || api->info(&active) != limit)
		msg = "REOPEN APP";
	else if (choice == 3)
		msg = "MENU RESTORE";
	else if (!limit)
		msg = "NO VALID CALIB";
	else if (d == 5 && active && active <= limit) {
		value = active;
		msg = "CURRENT BIAS";
	} else if (k == KEY_ACT_UP || k == KEY_ACT_DOWN || d == 7 || d == 9) {
		int v = (int)value + (d == 7 ? -10 : d == 9 ? 10 : k == KEY_ACT_UP ? 1 : -1);
		value = v < 1 ? 1u : (unsigned)v > limit ? limit : (unsigned)v;
		msg = "MENU APPLY TO TEST";
	} else if (!value)
		msg = "SET BIAS FIRST";
	else if (k == KEY_ACT_MENU) {
		msg = api->apply(point, value) ? "ACTIVE UNTIL REBOOT" : "TX REFUSED";
		api->info(&active);
	} else if (d == 0) {
		if (active != value)
			msg = "APPLY FIRST";
		else if (!store || slot == COUNT)
			msg = store ? "MEMORY FULL" : "NO APP STORAGE";
		else {
			Record old = records[slot];
			if (old.ceiling != limit)
				records[slot] = (Record){point, {0,0,0}, (uint8_t)limit};
			records[slot].bias[choice] = (uint8_t)value;
			if (store->save(TAG, records, sizeof records) == sizeof records)
				msg = "SAVED";
			else {
				records[slot] = old;
				msg = "RETRY AFTER 5 S";
			}
		}
	}
	return APPS_STAY;
}

static AppsResult_t tick(bool full)
{
	static const char *const labels[] = {"100 mW", "500 mW", "2.5 W", "MAX", "LOW"};
	char b[26];
	if (!full && !redraw)
		return APPS_STAY;
	redraw = false;
	Clear("TX POWER", "1.0");
	if (!api) {
		Print(2, "TX POWER SYSTEM", COLOR_WARN);
		Print(3, "PATCH REQUIRED", COLOR_WARN);
		Print(9, "EXIT BACK", COLOR_DIM);
		return APPS_STAY;
	}
	unsigned f = point & 0x7fffffffu;
	char *p = PutInt(Put(b, "TX "), f / 100000u);
	*p++ = '.';
	for (unsigned div = 10000; div; div /= 10)
		*p++ = '0' + f / div % 10;
	Put(p, point >> 31 ? " LOW" : " HIGH");
	Print(0, b, COLOR_DIM);
	Put(Put(b, "TARGET "), labels[choice == 3 && point >> 31 ? 4 : choice]);
	Print(1, b, COLOR_ACCENT);
	PutInt(Put(PutInt(Put(b,"BIAS "),value), " / "),limit);
	Print(2, choice == 3 ? "USE CHANNEL POWER" : b, COLOR_TEXT);
	PutInt(Put(b,"ACTIVE BIAS "),active);
	Print(3, active == 256 ? "OTHER POINT: TX OFF" : active ? b : "ACTIVE: CHANNEL", COLOR_TEXT);
	Print(4, msg, COLOR_WARN);
	Print(5, "1 100mW    2 500mW", COLOR_DIM);
	Print(6, "3 2.5W     4 RESET", COLOR_DIM);
	Print(7, "UP/DN 1    7/9 10", COLOR_DIM);
	Print(8, "MENU APPLY  0 SAVE", COLOR_DIM);
	Print(9, "5 CURRENT  EXIT BACK", COLOR_DIM);
	return APPS_STAY;
}

USER_APP("TX POWER", enter, key, tick, leave, "METER REQUIRED\n1-3 TARGET 4 RESET\nUP/DN BIAS 7/9 STEP10\nMENU APPLY EXIT TEST\n0 SAVE AFTER MEASURE\nREBOOT CLEARS LIMIT");
