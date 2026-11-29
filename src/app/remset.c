/* Open-UV5R-Mini: settings and the power-on picture over the remote link. See app/remset.h. */
#include "app/remset.h"
#include "app/monitor.h"
#if MON_ENABLE
#include "app/program.h"
#include "store/settings.h"

#define BOOT_LEN  0x8000u                /* the power-on picture, 128 x 128 RGB565 (app.c splash) */
#define BOOT_LINE 96u
#define HAVE_BOOT PROGRAM_ENABLE         /* its reading and writing is in program.c */

static uint32_t s_boot_ms;
static bool     s_boot;

static char *put(char *o, const char *s) { while (*s) *o++ = *s++; *o = 0; return o; }

static char *put_int(char *o, int v)
{
	char t[12];
	int n = 0;
	unsigned u = v < 0 ? 0u - (unsigned)v : (unsigned)v;

	if (v < 0)
		*o++ = '-';
	do
		t[n++] = (char)('0' + u % 10u);
	while ((u /= 10u) != 0);
	while (n)
		*o++ = t[--n];
	*o = 0;
	return o;
}

static const char *skip(const char *s) { while (*s == ' ') s++; return s; }

static bool word(const char **s, const char *w)
{
	const char *p = skip(*s);

	while (*w)
		if (*p++ != *w++)
			return false;
	if (*p && *p != ' ')
		return false;
	*s = skip(p);
	return true;
}

static bool dec(const char **s, int *v)
{
	const char *p = skip(*s);
	unsigned x = 0, n = 0;

	for (; *p >= '0' && *p <= '9' && n < 6u; p++, n++)
		x = x * 10u + (unsigned)(*p - '0');
	if (!n || (*p && *p != ' '))
		return false;
	*s = p;
	*v = (int)x;
	return true;
}

static void row_line(int id)
{
	static const char *const KIND[] = { "list", "text", "num", "dec", "step" };
	SetRow_t r;
	char b[128], *o;
	const char *q;

	if (!SETLIST_Get(id, &r))
		return;
	o = put_int(put(b, "@set "), id);
	*o++ = ' ';
	o = put(o, KIND[r.kind]);
	*o++ = ' ';
	o = put_int(o, r.a);
	*o++ = ' ';
	o = put_int(o, r.b);
	*o++ = ' ';
	for (q = r.name; *q && o < b + 80; q++)
		*o++ = *q;
	*o++ = '|';
	for (q = r.value ? r.value : ""; *q && o < b + sizeof b - 1; q++)
		*o++ = *q;
	*o = 0;
	MON_Line(b);
}

const char *REMSET_Command(const char *s)
{
	char b[128], t[24], *o;
	int n, from = 0, i;

	s = skip(s);
	if (!*s) {
		o = put_int(put(b, "@conf save="), SETTINGS_ENABLE_SAVE);
		put_int(put(o, " boot="), HAVE_BOOT && SETTINGS_ENABLE_SAVE ? (int)BOOT_LEN : 0);
		MON_Line(b);
		for (int sec = 0; sec < SETLIST_Sections(); sec++) {
			for (n = 0; SETLIST_Row(sec, n) >= 0; n++)
				;
			if (!n)
				continue;
			o = put_int(put(b, "@sec "), sec);
			*o++ = ' ';
			o = put_int(o, n);
			*o++ = ' ';
			put(o, SETLIST_Section(sec));
			MON_Line(b);
		}
		return 0;
	}
	if (word(&s, "sec")) {
		if (!dec(&s, &n) || n >= SETLIST_Sections())
			return "no such section";
		(void)dec(&s, &from);
		for (i = 0; i < 6; i++) {
			int id = SETLIST_Row(n, from + i);
			if (id < 0)
				return 0;
			row_line(id);
		}
		if (SETLIST_Row(n, from + i) >= 0)
			MON_Line("@more");
		return 0;
	}
	if (word(&s, "opt")) {
		SetRow_t r;
		if (!dec(&s, &n) || !SETLIST_Get(n, &r) || r.kind != SETK_LIST)
			return "no such list";
		(void)dec(&s, &from);
		for (i = 0; i < 3 && from < r.a; i++) {
			o = put(b, "@opt ");
			for (; from < r.a && o < b + 96; from++) {
				if (o != b + 5)
					*o++ = '|';
				o = put(o, SETLIST_Option(n, from, t));
			}
			MON_Line(b);
		}
		if (from < r.a)
			MON_Line("@more");
		return 0;
	}
	if (word(&s, "put")) {
		const char *why;
		if (!dec(&s, &n))
			return "no such setting";
		if (*s == ' ')                   /* the rest as it is: a name may have spaces */
			s++;
		why = SETLIST_Put(n, s);
		if (!why)
			row_line(n);
		return why;
	}
	return "set, set sec N, set opt ID, set put ID VALUE";
}

/* ------------------------------------------------------------------ the power-on picture */
bool REMSET_Busy(void) { return s_boot && gAppsUptimeMs - s_boot_ms < 1000u; }

#if HAVE_BOOT
static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static int unb64(char c)
{
	for (int i = 0; i < 64; i++)
		if (B64[i] == c)
			return i;
	return -1;
}
#endif

const char *REMSET_Boot(const char *s)
{
#if HAVE_BOOT
	uint8_t d[BOOT_LINE];
	char b[148], *o;
	int off, lines = 1;

	s_boot = true;
	s_boot_ms = gAppsUptimeMs;
	if (word(&s, "end"))
		return PROGRAM_PictureEnd() ? 0 : "the flash did not take it";
	if (word(&s, "r")) {
		if (!dec(&s, &off))
			return "boot r OFF";
		(void)dec(&s, &lines);
		for (; lines > 0 && off < (int)BOOT_LEN; lines--) {
			unsigned n = BOOT_LEN - (unsigned)off < BOOT_LINE ? BOOT_LEN - (unsigned)off : BOOT_LINE;
			PROGRAM_PictureRead((uint32_t)off, d, n);
			o = put_int(put(b, "@d "), off);
			*o++ = ' ';
			for (unsigned i = 0; i < n; i += 3u) {
				uint32_t v = (uint32_t)d[i] << 16 | (i + 1u < n ? (uint32_t)d[i + 1u] << 8 : 0) | (i + 2u < n ? d[i + 2u] : 0u);
				*o++ = B64[v >> 18];
				*o++ = B64[v >> 12 & 63u];
				*o++ = i + 1u < n ? B64[v >> 6 & 63u] : '=';
				*o++ = i + 2u < n ? B64[v & 63u] : '=';
			}
			*o = 0;
			MON_Line(b);
			off += (int)n;
		}
		return 0;
	}
	if (word(&s, "w")) {
		uint32_t acc = 0, bits = 0, n = 0;
		if (!dec(&s, &off))
			return "boot w OFF base64";
		for (s = skip(s); *s && *s != '='; s++) {
			int v = unb64(*s);
			if (v < 0 || n >= BOOT_LINE)
				return "damaged line";
			acc = acc << 6 | (uint32_t)v;
			bits += 6u;
			if (bits >= 8u) {
				bits -= 8u;
				d[n++] = (uint8_t)(acc >> bits);
			}
		}
		if (!n || (uint32_t)off + n > BOOT_LEN)
			return "outside the picture";
		return PROGRAM_PictureWrite((uint32_t)off, d, n) ? 0 : "the flash did not take it";
	}
	return "boot r OFF, boot w OFF base64, boot end";
#else
	(void)s;
	return "not in this build";
#endif
}
#endif
