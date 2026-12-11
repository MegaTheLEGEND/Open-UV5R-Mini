/* Open-UV5R-Mini: the screen's colors. See ui/theme.h.
 *
 * The system's screens read gTheme through the COLOR_* macros. An app changes it through SYS_FEATURE_THEME, and the
 * colors are kept in the external flash at 0xB000 (EXTFLASH_THEME_LO/HI, one sector, blank in the radios read):
 *
 *   +0   'T' 'H' 'M' '1'   magic
 *   +4   2                 version (1 is read too, without a font slot)
 *   +5   10                the number of colors
 *   +6   10 x uint16_t     the colors in THEME_* order, RGB565, low byte first
 *   +26  1                 the channel name's font slot: 0 built in, 1 or 2 ui/userfont.h's (version 2)
 *   +27  uint16_t          CRC16/XMODEM of the bytes before it (27 in version 2, 26 in version 1)
 *
 * A blank sector, or a record that fails its checks, leaves the defaults (THEME_Init).
 */
#include "ui/theme.h"
#include "app/program.h"
#include "app/updater.h"
#include "driver/extflash.h"
#include "radio/radio.h"
#include "store/settings.h"
#include "ui/userfont.h"

enum { THEME_REC_LEN = 6 + 2 * THEME_COUNT + 3 };

static const uint16_t s_default[THEME_COUNT] = {
	THEME_DEFAULT_BG, THEME_DEFAULT_BAR, THEME_DEFAULT_TEXT, THEME_DEFAULT_DIM, THEME_DEFAULT_FAINT,
	THEME_DEFAULT_ACCENT, THEME_DEFAULT_INFO, THEME_DEFAULT_RX, THEME_DEFAULT_TX, THEME_DEFAULT_WARN,
};

/* An ordinary .bss array: at 2026-12-11 the .bss region still had 1,792 bytes free (__bss_end 0x21900), while .ram2
 * had 12 left, so the theme does not take .ram2's last bytes. THEME_Init fills it at power-on all the same. */
uint16_t gTheme[THEME_COUNT];
_Static_assert(sizeof gTheme == 2 * THEME_COUNT, "the colors' layout changed");

/* The font slot of the record, 0 for the built-in font. One byte: the font itself is ui/userfont.c's. */
static uint8_t s_slot;

static uint16_t crc16(uint16_t crc, const uint8_t *p, unsigned n)
{
	while (n--) {
		crc ^= (uint16_t)(*p++ << 8);
		for (int i = 0; i < 8; i++)
			crc = (crc & 0x8000u) ? (uint16_t)((crc << 1) ^ 0x1021u) : (uint16_t)(crc << 1);
	}
	return crc;
}

/* one 8-bit channel of an RGB565 color: the LCD's five or six bits with the low ones copied in */
static int channel8(uint16_t c, unsigned shift, unsigned bits)
{
	int v = (c >> shift) & (int)((1u << bits) - 1u);
	return (v << (8u - bits)) | (v >> (2u * bits - 8u));
}

/* How far apart two colors are in brightness (0 to 255): the weighted sum of their 8-bit channels (0.299 R, 0.587 G,
 * 0.114 B). Text is read by brightness, not by hue: green on a mint-colored row has a large sum of differences and
 * cannot be read. */
static unsigned bright(uint16_t c)
{
	return (unsigned)(299 * channel8(c, 11, 5) + 587 * channel8(c, 5, 6) + 114 * channel8(c, 0, 5)) / 1000u;
}

static unsigned brightness_gap(uint16_t a, uint16_t b)
{
	unsigned x = bright(a), y = bright(b);

	return x > y ? x - y : y - x;
}

/* How different two colors are: the sum of their 8-bit red, green and blue differences. A color too close to the
 * background cannot be read (THEME_Set's checks). */
static unsigned contrast(uint16_t a, uint16_t b)
{
	int r = channel8(a, 11, 5) - channel8(b, 11, 5);
	int g = channel8(a, 5, 6) - channel8(b, 5, 6);
	int l = channel8(a, 0, 5) - channel8(b, 0, 5);

	if (r < 0)
		r = -r;
	if (g < 0)
		g = -g;
	if (l < 0)
		l = -l;
	return (unsigned)(r + g + l);
}

static void defaults(void)
{
	for (unsigned i = 0; i < THEME_COUNT; i++)
		gTheme[i] = s_default[i];
}

#if SETTINGS_ENABLE_SAVE
static void record_make(uint8_t *b, const uint16_t *c, unsigned slot)
{
	uint16_t crc;

	b[0] = 'T';
	b[1] = 'H';
	b[2] = 'M';
	b[3] = '1';
	b[4] = 2;
	b[5] = (uint8_t)THEME_COUNT;
	for (unsigned i = 0; i < THEME_COUNT; i++) {
		b[6 + 2u * i] = (uint8_t)c[i];
		b[7 + 2u * i] = (uint8_t)(c[i] >> 8);
	}
	b[26] = (uint8_t)slot;
	crc = crc16(0, b, 6 + 2 * THEME_COUNT + 1);
	b[27] = (uint8_t)crc;
	b[28] = (uint8_t)(crc >> 8);
}
#endif

/* the record into c and its font slot; false (and neither touched) when there is none or it is not valid */
static bool record_read(uint16_t *c, unsigned *slot)
{
	uint8_t b[THEME_REC_LEN];
	unsigned n = 6 + 2 * THEME_COUNT;

	EXTFLASH_Read(EXTFLASH_THEME_LO, b, sizeof b);
	if (b[0] != 'T' || b[1] != 'H' || b[2] != 'M' || b[3] != '1' || b[5] != THEME_COUNT)
		return false;
	if (b[4] == 1u) {                    /* before the fonts: no slot, the CRC right after the colors */
		if ((uint16_t)(b[n] | b[n + 1] << 8) != crc16(0, b, n))
			return false;
		*slot = 0;
	} else if (b[4] == 2u) {
		if (b[26] > UFONT_SLOTS || (uint16_t)(b[n + 1] | b[n + 2] << 8) != crc16(0, b, n + 1))
			return false;
		*slot = b[26];
	} else {
		return false;
	}
	for (unsigned i = 0; i < THEME_COUNT; i++)
		c[i] = (uint16_t)(b[6 + 2u * i] | b[7 + 2u * i] << 8);
	return true;
}

static bool record_save(const uint16_t *c, unsigned slot)
{
#if SETTINGS_ENABLE_SAVE
	uint8_t b[THEME_REC_LEN];

	record_make(b, c, slot);
	if (EXTFLASH_Erase4K(EXTFLASH_THEME_LO) != 0)
		return false;
	return EXTFLASH_Program(EXTFLASH_THEME_LO, b, sizeof b) == 0;
#else
	(void)c;
	(void)slot;
	return false;
#endif
}

extern uint32_t gAppsUptimeMs;           /* since power-on (app/apps.h) */
#define THEME_GAP_MS 1000u               /* at most one write in this long: an app in a loop must not wear the sector out */
static uint32_t s_last;
static bool     s_wrote;

/* As the memory channels' save: not while transmitting, an update or a programming session has the radio, and not
 * twice within THEME_GAP_MS. */
static bool writable(void)
{
#if SETTINGS_ENABLE_SAVE
	if (s_wrote && gAppsUptimeMs - s_last < THEME_GAP_MS)
		return false;
	return RADIO_State() != RADIO_TX && !UPD_Busy() && !PROGRAM_Busy();
#else
	return false;
#endif
}

uint16_t THEME_Get(unsigned role)
{
	return role < THEME_COUNT ? gTheme[role] : 0;
}

bool THEME_Set(const uint16_t *c, unsigned n)
{
	/* what a color may not be: unreadable on the background (BAR has no minimum) */
	static const struct {
		uint8_t  role;
		uint16_t least;
	} needs[] = {
		{ THEME_TEXT, 300 }, { THEME_DIM, 150 }, { THEME_RX, 200 }, { THEME_TX, 200 },
		{ THEME_WARN, 200 }, { THEME_ACCENT, 200 }, { THEME_INFO, 200 },
	};

	if (!c || n != THEME_COUNT)
		return false;
	for (unsigned i = 0; i < sizeof needs / sizeof needs[0]; i++)
		if (contrast(c[needs[i].role], c[THEME_BG]) < needs[i].least)
			return false;
	/* text drawn on a bar or on a selected row (the menu's highlight is ACCENT) */
	if (brightness_gap(c[THEME_TEXT], c[THEME_ACCENT]) < 90 || brightness_gap(c[THEME_TEXT], c[THEME_BAR]) < 100 ||
	    brightness_gap(c[THEME_DIM], c[THEME_BAR]) < 40)
		return false;
	if (!writable() || !record_save(c, s_slot))
		return false;
	s_wrote = true;
	s_last = gAppsUptimeMs;
	for (unsigned i = 0; i < THEME_COUNT; i++)
		gTheme[i] = c[i];
	APP_ThemeChanged();
	return true;
}

unsigned THEME_FontGet(void)
{
	return s_slot;
}

bool THEME_FontSet(unsigned slot)
{
	char    name[17];
	uint8_t w, h;

	if (slot > UFONT_SLOTS)
		return false;
	if (slot && !UFONT_SlotInfo(slot, name, &w, &h))
		return false;
	if (!writable() || !record_save(gTheme, slot))
		return false;
	s_wrote = true;
	s_last = gAppsUptimeMs;
	s_slot = (uint8_t)slot;
	(void)UFONT_Reload();
	APP_ThemeChanged();
	return true;
}

/* The colors only: the font slot stays, so its record is written again rather than the sector erased. */
bool THEME_Reset(void)
{
	if (!writable() || !record_save(s_default, s_slot))
		return false;
	s_wrote = true;
	s_last = gAppsUptimeMs;
	defaults();
	APP_ThemeChanged();
	return true;
}

void THEME_Init(bool read_flash)
{
	uint16_t c[THEME_COUNT];
	unsigned slot = 0;

	defaults();
	s_slot = 0;
	if (read_flash && record_read(c, &slot)) {
		for (unsigned i = 0; i < THEME_COUNT; i++)
			gTheme[i] = c[i];
		s_slot = (uint8_t)slot;
	}
}
