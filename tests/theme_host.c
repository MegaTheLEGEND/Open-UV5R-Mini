/* PC test of ui/theme.c (tests/theme_host.py builds and runs it): the theme record, the colors and their checks.
 *
 * What it asserts:
 *  - a blank sector and a record with the wrong magic, version, count or CRC leave the defaults;
 *  - a valid record is read, byte for byte as docs/RE-NOTES.md and src/ui/theme.c describe it, version 1 as well as
 *    version 2 with its font slot;
 *  - THEME_Init(false) (EXIT held at power-on) does not read the flash at all;
 *  - THEME_Set refuses a length other than 10 and every unreadable color, and changes neither the flash nor gTheme;
 *  - a good theme is erased and programmed, read back by THEME_Init, and the screens are asked to draw again;
 *  - THEME_Reset puts the default colors back and keeps the font slot, which its record says;
 *  - no write while transmitting, an update or a programming session has the radio, or when the flash fails.
 */
#include <stdio.h>
#include <string.h>
#include "driver/extflash.h"
#include "radio/radio.h"
#include "ui/theme.h"
#include "ui/userfont.h"

uint32_t gAppsUptimeMs;                  /* the clock theme.c's write gap reads */
/* every call below is a new moment, a long one after the last; (THEME_Set)(...) is the call itself */
#define THEME_Set(c, n)  (gAppsUptimeMs += 5000u, (THEME_Set)((c), (n)))
#define THEME_Reset()    (gAppsUptimeMs += 5000u, (THEME_Reset)())

static int fails;

/* the radio's side, as app.c has it */
static RadioState_t s_state;
static bool         s_upd, s_prog;
static int          s_redraws;

RadioState_t RADIO_State(void) { return s_state; }
bool UPD_Busy(void) { return s_upd; }
bool PROGRAM_Busy(void) { return s_prog; }
void APP_ThemeChanged(void) { s_redraws++; }

/* ui/userfont.c's: the font itself, and its tests, are in tests/userfont_host.c. A slot with a font, or none, of this
 * size (a 6 x 8 font fits the menus). */
static bool     s_font;
static unsigned s_font_w = 6, s_font_h = 8;

bool UFONT_SlotInfo(unsigned slot, char name[17], uint8_t *w, uint8_t *h)
{
	if (!s_font || slot < 1 || slot > 2)
		return false;
	if (name)
		strcpy(name, "TINY");
	if (w)
		*w = (uint8_t)s_font_w;
	if (h)
		*h = (uint8_t)s_font_h;
	return true;
}
bool UFONT_Reload(void) { return s_font; }
bool UFONT_SysReload(void) { return s_font; }
bool UFONT_SysReady(void) { return s_font; }
void UFONT_Init(void) { }
void UFONT_SysInit(void) { }

/* a sector's worth of external flash at 0xB000 */
#define SECTOR 0x1000u
static uint8_t s_flash[SECTOR];
static int     s_reads, s_erases, s_programs;
static bool    s_erase_ok = true, s_program_ok = true;

void EXTFLASH_Read(uint32_t addr, uint8_t *buf, uint32_t len)
{
	s_reads++;
	for (uint32_t i = 0; i < len; i++) {
		uint32_t a = addr + i;
		buf[i] = a >= EXTFLASH_THEME_LO && a < EXTFLASH_THEME_HI ? s_flash[a - EXTFLASH_THEME_LO] : 0xFFu;
	}
}

int EXTFLASH_Erase4K(uint32_t addr)
{
	s_erases++;
	if (!s_erase_ok || addr != EXTFLASH_THEME_LO)
		return -1;
	memset(s_flash, 0xFF, sizeof s_flash);
	return 0;
}

int EXTFLASH_Program(uint32_t addr, const uint8_t *buf, uint32_t len)
{
	s_programs++;
	if (!s_program_ok || addr != EXTFLASH_THEME_LO || len > sizeof s_flash)
		return -1;
	memcpy(s_flash, buf, len);
	return 0;
}

static const uint16_t DEFAULTS[THEME_COUNT] = {
	THEME_DEFAULT_BG, THEME_DEFAULT_BAR, THEME_DEFAULT_TEXT, THEME_DEFAULT_DIM, THEME_DEFAULT_FAINT,
	THEME_DEFAULT_ACCENT, THEME_DEFAULT_INFO, THEME_DEFAULT_RX, THEME_DEFAULT_TX, THEME_DEFAULT_WARN,
};

/* the record as src/ui/theme.c and docs/RE-NOTES.md say: magic, version, count, ten colors, CRC of the 26 (version 1,
 * before the font slot) */
static uint16_t crc16(uint16_t crc, const uint8_t *p, unsigned n)
{
	while (n--) {
		crc ^= (uint16_t)(*p++ << 8);
		for (int i = 0; i < 8; i++)
			crc = (crc & 0x8000u) ? (uint16_t)((crc << 1) ^ 0x1021u) : (uint16_t)(crc << 1);
	}
	return crc;
}

static void record(uint8_t *b, const uint16_t *c)
{
	uint16_t crc;

	memset(b, 0, 28);
	b[0] = 'T'; b[1] = 'H'; b[2] = 'M'; b[3] = '1'; b[4] = 1; b[5] = THEME_COUNT;
	for (unsigned i = 0; i < THEME_COUNT; i++) {
		b[6 + 2u * i] = (uint8_t)c[i];
		b[7 + 2u * i] = (uint8_t)(c[i] >> 8);
	}
	crc = crc16(0, b, 6 + 2 * THEME_COUNT);
	b[6 + 2 * THEME_COUNT] = (uint8_t)crc;
	b[7 + 2 * THEME_COUNT] = (uint8_t)(crc >> 8);
}

/* version 2: the same, then the channel name's font slot and the CRC of the 27 bytes before it */
static void record2(uint8_t *b, const uint16_t *c, unsigned slot)
{
	uint16_t crc;

	memset(b, 0, 29);
	b[0] = 'T'; b[1] = 'H'; b[2] = 'M'; b[3] = '1'; b[4] = 2; b[5] = THEME_COUNT;
	for (unsigned i = 0; i < THEME_COUNT; i++) {
		b[6 + 2u * i] = (uint8_t)c[i];
		b[7 + 2u * i] = (uint8_t)(c[i] >> 8);
	}
	b[26] = (uint8_t)slot;
	crc = crc16(0, b, 27);
	b[27] = (uint8_t)crc;
	b[28] = (uint8_t)(crc >> 8);
}

/* version 3: the channel name's font slot, the system font's slot, and the CRC of the 28 bytes before it */
static void record3(uint8_t *b, const uint16_t *c, unsigned slot, unsigned sys)
{
	uint16_t crc;

	memset(b, 0, 30);
	b[0] = 'T'; b[1] = 'H'; b[2] = 'M'; b[3] = '1'; b[4] = 3; b[5] = THEME_COUNT;
	for (unsigned i = 0; i < THEME_COUNT; i++) {
		b[6 + 2u * i] = (uint8_t)c[i];
		b[7 + 2u * i] = (uint8_t)(c[i] >> 8);
	}
	b[26] = (uint8_t)slot;
	b[27] = (uint8_t)sys;
	crc = crc16(0, b, 28);
	b[28] = (uint8_t)crc;
	b[29] = (uint8_t)(crc >> 8);
}

static void put_record(const uint16_t *c)
{
	memset(s_flash, 0xFF, sizeof s_flash);
	record(s_flash, c);
}

static void put_record2(const uint16_t *c, unsigned slot)
{
	memset(s_flash, 0xFF, sizeof s_flash);
	record2(s_flash, c, slot);
}

static void put_record3(const uint16_t *c, unsigned slot, unsigned sys)
{
	memset(s_flash, 0xFF, sizeof s_flash);
	record3(s_flash, c, slot, sys);
}

static void ok(bool cond, const char *what)
{
	printf("%s %s\n", cond ? "ok  " : "FAIL", what);
	if (!cond)
		fails++;
}

static bool same(const uint16_t *c)
{
	for (unsigned i = 0; i < THEME_COUNT; i++)
		if (gTheme[i] != c[i])
			return false;
	return true;
}

static bool defaults_now(void)
{
	return same(DEFAULTS);
}

/* THEME_Set with only role changed to color: refused, and nothing written */
static bool refused(unsigned role, uint16_t color)
{
	uint16_t c[THEME_COUNT];
	int      e = s_erases, p = s_programs, r = s_redraws;

	memcpy(c, DEFAULTS, sizeof c);
	c[role] = color;
	return !THEME_Set(c, THEME_COUNT) && defaults_now() && s_erases == e && s_programs == p
	       && s_redraws == r;
}

int main(void)
{
	uint16_t c[THEME_COUNT];
	uint8_t  want[30];
	int      r;

	/* a blank sector: the defaults */
	memset(s_flash, 0xFF, sizeof s_flash);
	THEME_Init(true);
	ok(defaults_now(), "blank flash: the defaults");
	ok(THEME_Get(THEME_BG) == THEME_DEFAULT_BG && THEME_Get(THEME_WARN) == THEME_DEFAULT_WARN,
	   "THEME_Get reads the roles in COLOR_* order");
	ok(THEME_Get(THEME_COUNT) == 0 && THEME_Get(99) == 0, "a role that is not there reads 0");

	/* EXIT held at power-on: no read at all, and the defaults */
	r = s_reads;
	THEME_Init(false);
	ok(s_reads == r && defaults_now(), "THEME_Init(false): the defaults, and the flash is not read");

	/* a valid record */
	memcpy(c, DEFAULTS, sizeof c);
	c[THEME_RX] = RGB565(0, 255, 0);
	put_record(c);
	THEME_Init(true);
	ok(same(c), "a valid record: its colors");
	ok(THEME_FontGet() == 0, "version 1 has no font slot: the built-in font");

	/* version 2: the font slot after the colors */
	put_record2(c, 1);
	THEME_Init(true);
	ok(same(c) && THEME_FontGet() == 1, "a version 2 record: its colors and its font slot");
	ok(THEME_SysFontGet() == 0, "and no system font: a version 2 record has no such slot");

	/* version 3: the system font's slot after the channel name's */
	s_font = true;
	put_record3(c, 1, 2);
	THEME_Init(true);
	ok(same(c) && THEME_FontGet() == 1 && THEME_SysFontGet() == 2, "a version 3 record: its colors and both slots");
	put_record3(c, 0, 3);
	THEME_Init(true);
	ok(defaults_now() && THEME_FontGet() == 0 && THEME_SysFontGet() == 0,
	   "a system slot that is not there: the defaults");
	put_record3(c, 1, 1);
	s_flash[29] ^= 1;
	THEME_Init(true);
	ok(defaults_now() && THEME_SysFontGet() == 0, "a version 3 record with a bad CRC: the defaults");
	put_record2(c, 3);
	THEME_Init(true);
	ok(defaults_now() && THEME_FontGet() == 0, "a font slot that is not there: the defaults");
	put_record2(c, 1);
	s_flash[27] ^= 1;
	THEME_Init(true);
	ok(defaults_now() && THEME_FontGet() == 0, "a version 2 record with a bad CRC: the defaults");

	/* and the ways a record is not valid */
	put_record(c);
	s_flash[0] = 'X';
	THEME_Init(true);
	ok(defaults_now(), "wrong magic: the defaults");
	put_record(c);
	s_flash[4] = 2;
	THEME_Init(true);
	ok(defaults_now(), "wrong version: the defaults");
	put_record(c);
	s_flash[5] = 9;
	THEME_Init(true);
	ok(defaults_now(), "wrong count: the defaults");
	put_record(c);
	s_flash[10] ^= 0x01u;
	THEME_Init(true);
	ok(defaults_now(), "a bad CRC: the defaults");

	/* a length other than 10, and the unreadable colors */
	THEME_Init(true);
	memcpy(c, DEFAULTS, sizeof c);
	r = s_erases;
	ok(!THEME_Set(c, 9) && s_erases == r && defaults_now(), "9 colors: refused, nothing written");
	ok(!THEME_Set(0, THEME_COUNT), "no colors at all: refused");
	ok(refused(THEME_TEXT, THEME_DEFAULT_BG), "TEXT on BG (no contrast): refused");
	ok(refused(THEME_DIM, RGB565(20, 20, 20)), "DIM too close to BG: refused");
	ok(refused(THEME_RX, RGB565(20, 20, 20)), "RX too close to BG: refused");
	ok(refused(THEME_TX, RGB565(20, 20, 20)), "TX too close to BG: refused");
	ok(refused(THEME_ACCENT, THEME_DEFAULT_TEXT), "a selected row you cannot read (TEXT on ACCENT): refused");
	ok(refused(THEME_BAR, THEME_DEFAULT_TEXT), "TEXT on a bar of its own color: refused");
	{
		/* green text on a mint row: the channels differ a lot, the brightness does not */
		uint16_t m[THEME_COUNT];
		int      e = s_erases;

		memcpy(m, DEFAULTS, sizeof m);
		m[THEME_TEXT] = RGB565(128, 255, 128);
		m[THEME_ACCENT] = RGB565(0, 255, 160);
		ok(!THEME_Set(m, THEME_COUNT) && s_erases == e, "green text on a mint selection: refused (brightness, not hue)");
	}
	ok(refused(THEME_WARN, RGB565(20, 20, 20)), "WARN too close to BG: refused");
	ok(refused(THEME_ACCENT, RGB565(20, 20, 20)), "ACCENT too close to BG: refused");
	ok(refused(THEME_INFO, RGB565(20, 20, 20)), "INFO too close to BG: refused");
	{
		uint16_t dark[THEME_COUNT];
		memcpy(dark, DEFAULTS, sizeof dark);
		dark[THEME_BAR] = THEME_DEFAULT_BG;
		dark[THEME_FAINT] = THEME_DEFAULT_BG;
		r = s_erases;
		ok(THEME_Set(dark, THEME_COUNT) && s_erases == r + 1, "BAR and FAINT have no minimum: accepted");
	}

	/* a good theme: erased, programmed as the record says, read back */
	THEME_Reset();
	memcpy(c, DEFAULTS, sizeof c);
	c[THEME_ACCENT] = RGB565(255, 0, 255);
	c[THEME_TX] = RGB565(255, 80, 80);
	record3(want, c, 0, 0);
	r = s_redraws;
	s_erases = s_programs = 0;
	ok(THEME_Set(c, THEME_COUNT), "a readable theme: accepted");
	ok(same(c), "gTheme is the theme");
	ok(s_erases == 1 && s_programs == 1, "the sector is erased and the record programmed");
	ok(memcmp(s_flash, want, sizeof want) == 0, "the record is magic, version, count, colors, slot, CRC");
	ok(s_redraws == r + 1, "the screens are asked to draw again");
	THEME_Init(true);
	ok(same(c), "THEME_Set then THEME_Init: the same colors (a restart)");

	/* reset: the colors only, the font slot stays */
	put_record2(c, 1);
	THEME_Init(true);
	s_erases = s_programs = 0;
	ok(THEME_Reset(), "THEME_Reset: accepted");
	ok(s_erases == 1 && s_programs == 1 && defaults_now() && THEME_FontGet() == 1,
	   "the defaults stand and the font slot stays");
	record3(want, DEFAULTS, 1, 0);
	ok(memcmp(s_flash, want, sizeof want) == 0, "the record says the default colors and slot 1, and no system font");
	THEME_Init(true);
	ok(defaults_now() && THEME_FontGet() == 1, "and that is what a restart shows");

	/* the system font: a slot of at most 6 x 8, and the other settings stay */
	s_font = true;
	s_font_w = 6;
	s_font_h = 8;
	put_record3(DEFAULTS, 1, 0);
	THEME_Init(true);
	gAppsUptimeMs += 5000u;
	ok(!THEME_SysFontSet(3) && THEME_SysFontGet() == 0, "slot 3 for the menus: refused");
	s_font_w = 7;
	gAppsUptimeMs += 5000u;
	ok(!THEME_SysFontSet(1), "7 columns for the menus: refused (the cell is 6)");
	s_font_w = 6;
	s_font_h = 9;
	gAppsUptimeMs += 5000u;
	ok(!THEME_SysFontSet(1), "9 rows for the menus: refused (the cell is 8)");
	s_font_h = 8;
	s_font = false;
	gAppsUptimeMs += 5000u;
	ok(!THEME_SysFontSet(1), "an empty slot for the menus: refused");
	s_font = true;
	s_erases = s_programs = 0;
	gAppsUptimeMs += 5000u;
	ok(THEME_SysFontSet(1) && THEME_SysFontGet() == 1, "a 6 x 8 slot for the menus: accepted");
	ok(THEME_FontGet() == 1 && defaults_now(), "and the channel name's font and the colors stay");
	record3(want, DEFAULTS, 1, 1);
	ok(s_erases == 1 && s_programs == 1 && memcmp(s_flash, want, sizeof want) == 0,
	   "the record says both slots, the colors and the CRC");
	THEME_Init(true);
	ok(THEME_SysFontGet() == 1 && THEME_FontGet() == 1, "a restart: both slots again");
	gAppsUptimeMs += 5000u;
	ok(THEME_SysFontSet(0) && THEME_SysFontGet() == 0 && THEME_FontGet() == 1, "back to the built-in menus: the name's font stays");
	ok(!(THEME_SysFontSet)(0), "within a second of the last write: refused");
	gAppsUptimeMs += 1000u;
	ok((THEME_SysFontSet)(0), "a second later: accepted");
	s_state = RADIO_TX;
	gAppsUptimeMs += 5000u;
	ok(!THEME_SysFontSet(1), "transmitting: refused");
	s_state = RADIO_RX;
	s_prog = true;
	gAppsUptimeMs += 5000u;
	ok(!THEME_SysFontSet(1), "programming: refused");
	s_prog = false;

	/* the guards: no write with the radio transmitting, updating or programming */
	memcpy(c, DEFAULTS, sizeof c);
	c[THEME_INFO] = RGB565(0, 255, 255);
	s_erases = s_programs = 0;
	s_state = RADIO_TX;
	ok(!THEME_Set(c, THEME_COUNT) && !THEME_Reset() && s_erases == 0, "transmitting: refused, nothing written");
	s_state = RADIO_RX;
	s_upd = true;
	ok(!THEME_Set(c, THEME_COUNT) && !THEME_Reset() && s_erases == 0, "an update coming in: refused");
	s_upd = false;
	s_prog = true;
	ok(!THEME_Set(c, THEME_COUNT) && !THEME_Reset() && s_erases == 0, "programming: refused");
	s_prog = false;

	/* the flash failing, and a theme already set */
	s_erase_ok = false;
	ok(!THEME_Set(c, THEME_COUNT) && defaults_now(), "a failed erase: refused, gTheme unchanged");
	s_erase_ok = true;
	s_program_ok = false;
	ok(!THEME_Set(c, THEME_COUNT) && defaults_now(), "a failed program: refused, gTheme unchanged");
	s_program_ok = true;

	/* a write too soon after the last is refused, one a second later is not */
	{
		uint16_t g[THEME_COUNT];
		int e;

		memcpy(g, DEFAULTS, sizeof g);
		ok(THEME_Reset(), "the gap: a first write");
		e = s_erases;
		ok(!(THEME_Set)(g, THEME_COUNT) && s_erases == e, "the gap: a second write at once is refused, nothing erased");
		gAppsUptimeMs += 1000u;
		ok((THEME_Set)(g, THEME_COUNT), "the gap: accepted a second later");
	}

	printf(fails ? "FAIL: %d\n" : "all ok\n", fails);
	return fails != 0;
}
