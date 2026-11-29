/* Open-UV5R-Mini: the APRS settings in their 10 saved bytes (radio/aprs.h AprsConf_t). In a header because the APRS
 * app (a module of its own) and the system (the settings on the web page, app.c) each have a copy. */
#ifndef RADIO_APRSCONF_H
#define RADIO_APRSCONF_H

#include "radio/aprs.h"

static const struct { char table, code; const char *name; } APRSCONF_ICONS[APRS_ICONS] = {
	{ '/', '[', "PERSON" }, { '/', '>', "CAR" }, { '/', '-', "HOUSE" }, { '/', 'b', "BIKE" },
	{ '/', 'k', "TRUCK" },  { '/', 'R', "RV" },  { '/', 'Y', "BOAT" },  { '/', 'j', "JEEP" },
};

/* ------------------------------------------------------------------ settings in 10 bytes (80 bits)
 * call 6 x 6 bits (0 space, 1-26 A-Z, 27-36 0-9), SSID 4, latitude in 1/10 minute + 54000 (17 bits),
 * longitude + 108000 (18), icon 3, beacon every 2 */
static void aprsconf_put_bits(uint8_t *o, unsigned *at, uint32_t v, unsigned n)
{
	for (unsigned k = 0; k < n; k++, (*at)++)
		if (v >> k & 1u)
			o[*at >> 3] |= (uint8_t)(1u << (*at & 7u));
}

static uint32_t aprsconf_get_bits(const uint8_t *in, unsigned *at, unsigned n)
{
	uint32_t v = 0;
	for (unsigned k = 0; k < n; k++, (*at)++)
		if (in[*at >> 3] >> (*at & 7u) & 1u)
			v |= 1u << k;
	return v;
}

static int32_t aprsconf_clamp(int32_t v, int32_t lim)
{
	return v > lim ? lim : v < -lim ? -lim : v;
}

static int32_t aprsconf_div10(int32_t v)          /* rounded, either sign */
{
	return v >= 0 ? (v + 5) / 10 : -((-v + 5) / 10);
}

static void aprsconf_pack(const AprsConf_t *c, uint8_t out[APRS_PACK_LEN])
{
	unsigned at = 0;

	for (unsigned i = 0; i < APRS_PACK_LEN; i++)
		out[i] = 0;
	for (unsigned i = 0; i < 6; i++) {
		char ch = c->call[i];
		uint32_t v = 0;
		if (ch >= 'A' && ch <= 'Z')
			v = (uint32_t)(ch - 'A' + 1);
		else if (ch >= '0' && ch <= '9')
			v = (uint32_t)(ch - '0' + 27);
		if (!ch)
			for (; i < 6; i++)
				aprsconf_put_bits(out, &at, 0, 6);
		else
			aprsconf_put_bits(out, &at, v, 6);
		if (!ch)
			break;
	}
	aprsconf_put_bits(out, &at, c->ssid & 15u, 4);
	aprsconf_put_bits(out, &at, (uint32_t)(aprsconf_div10(aprsconf_clamp(c->lat, APRS_LAT_MAX)) + 54000), 17);
	aprsconf_put_bits(out, &at, (uint32_t)(aprsconf_div10(aprsconf_clamp(c->lon, APRS_LON_MAX)) + 108000), 18);
	aprsconf_put_bits(out, &at, c->icon % APRS_ICONS, 3);
	aprsconf_put_bits(out, &at, c->every & 3u, 2);
}

static void aprsconf_unpack(const uint8_t in[APRS_PACK_LEN], AprsConf_t *c)
{
	unsigned at = 0, n = 0;

	for (unsigned i = 0; i < 6; i++) {
		uint32_t v = aprsconf_get_bits(in, &at, 6);
		if (v >= 1u && v <= 26u)
			c->call[n++] = (char)('A' + v - 1u);
		else if (v >= 27u && v <= 36u)
			c->call[n++] = (char)('0' + v - 27u);
	}
	c->call[n] = 0;
	c->ssid = (uint8_t)aprsconf_get_bits(in, &at, 4);
	c->lat = aprsconf_clamp(((int32_t)aprsconf_get_bits(in, &at, 17) - 54000) * 10, APRS_LAT_MAX);
	c->lon = aprsconf_clamp(((int32_t)aprsconf_get_bits(in, &at, 18) - 108000) * 10, APRS_LON_MAX);
	c->icon = (uint8_t)aprsconf_get_bits(in, &at, 3);
	c->every = (uint8_t)aprsconf_get_bits(in, &at, 2);
	if (!n)                               /* all bytes 0 (never set): no position either */
		c->lat = c->lon = 0;
}

#endif
