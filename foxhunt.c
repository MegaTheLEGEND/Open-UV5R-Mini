/*
 * FOXHUNT 1.1
 * Simple direction-finding / fox-hunt helper
 *
 * Baofeng UV-5R Mini – Open Firmware 1.0.26+
 *
 * - Live signal strength (dBm + S-units)
 * - Rising audio tone with signal strength
 * - Peak hold
 * - Rough distance estimate (miles / feet)
 * - Lock frequency or follow VFO
 *
 * NOTE: Distance is only a rough guess.
 *       Expect 2×–5× error in the real world.
 */

#include "app/userapp.h"
#include "app/apps.h"
#include "radio/radio.h"

#include <stdint.h>
#include <stdbool.h>

#define APP_VERSION "1.1"

/* ---------- tuning ---------- */
#define SAMPLE_SETTLE_US   2500
#define TONE_MIN_HZ         400
#define TONE_MAX_HZ        2200
#define TONE_UPDATE_MS         80

#define RSSI_MIN_DBM       -130
#define RSSI_MAX_DBM        -40

/* ---------- state ---------- */
static uint32_t s_freq;
static uint32_t s_saved_freq;

static int16_t  s_dbm;
static int16_t  s_peak_dbm;
static uint8_t  s_sunit;

static bool     s_locked;
static bool     s_tone_on;
static bool     s_peak_hold;
static bool     s_probe_ok;

static uint32_t s_next_tone_ms;
static bool     s_redraw;

/* ---------- helpers ---------- */
static int16_t read_level(uint32_t f)
{
    uint16_t raw = RADIO_ProbeRssi(f, SAMPLE_SETTLE_US);
    return (int16_t)(((int32_t)raw / 2) - 160);
}

static uint8_t dbm_to_sunit(int16_t dbm)
{
    if (dbm < -121) return 0;
    if (dbm >=  -73) return 9;
    int16_t v = (int16_t)((dbm + 127) / 6);
    if (v < 0) v = 0;
    if (v > 9) v = 9;
    return (uint8_t)v;
}

/*
 * Rough distance estimate for typical handheld fox hunts
 * (≈5 W or less, rubber-duck antennas, 2 m / 70 cm).
 * These brackets are a bit tighter than free-space theory
 * because real handheld paths are lossier.
 *
 * Still expect 2×–5× error in the field.
 */
static const char *distance_guess(int16_t dbm)
{
    if (dbm >= -52) return "VERY CLOSE    <100 ft";
    if (dbm >= -62) return "CLOSE       100-250 ft";
    if (dbm >= -72) return "NEAR       250-600 ft";
    if (dbm >= -82) return "MEDIUM    0.15-0.4 mi";
    if (dbm >= -92) return "FAR         0.4-1.0 mi";
    if (dbm >= -102) return "DISTANT     1.0-2.0 mi";
    return "VERY FAR      >2 mi";
}

static uint16_t dbm_to_tone(int16_t dbm)
{
    if (dbm <= RSSI_MIN_DBM) return TONE_MIN_HZ;
    if (dbm >= RSSI_MAX_DBM) return TONE_MAX_HZ;

    int32_t range = RSSI_MAX_DBM - RSSI_MIN_DBM;
    int32_t pos   = dbm - RSSI_MIN_DBM;
    int32_t hz    = TONE_MIN_HZ + (pos * (TONE_MAX_HZ - TONE_MIN_HZ)) / range;
    return (uint16_t)hz;
}

/* ---------- drawing ---------- */
static void draw_screen(bool full)
{
    char line[22];
    char *p;
    char mhz[12];

    if (full)
        Clear("FOXHUNT", s_locked ? "LOCK" : "VFO");

    /* Frequency */
    APPS_FormatMhz(mhz, s_freq);
    p = line;
    p = Put(p, "FREQ ");
    p = Put(p, mhz);
    *p = '\0';
    UI_PrintString(line, 0, 14, COLOR_TEXT, COLOR_BG, 1);

    /* Big dBm number */
    p = line;
    p = PutInt(p, s_dbm);
    p = Put(p, " dBm");
    *p = '\0';
    PrintBig(36, line, COLOR_ACCENT);

    /* S-unit + peak */
    p = line;
    p = Put(p, "S");
    p = PutInt(p, s_sunit);
    if (s_peak_hold) {
        p = Put(p, "   PK ");
        p = PutInt(p, s_peak_dbm);
    }
    *p = '\0';
    UI_PrintString(line, 0, 58, COLOR_TEXT, COLOR_BG, 1);

    /* Distance estimate */
    UI_PrintString(distance_guess(s_dbm), 0, 72, COLOR_INFO, COLOR_BG, 1);

    /* Tone status */
    UI_PrintString(s_tone_on ? "TONE ON   * = TOGGLE" : "TONE OFF  * = TOGGLE",
                   0, 90, COLOR_DIM, COLOR_BG, 1);

    /* Signal bar */
    {
        uint8_t width;
        if (s_dbm <= RSSI_MIN_DBM)      width = 0;
        else if (s_dbm >= RSSI_MAX_DBM) width = 120;
        else width = (uint8_t)(((int32_t)(s_dbm - RSSI_MIN_DBM) * 120) /
                               (RSSI_MAX_DBM - RSSI_MIN_DBM));

        ST7735S_FillRect(4, 104, 120, 8, COLOR_FAINT);
        if (width > 0)
            ST7735S_FillRect(4, 104, width, 8, COLOR_RX);
    }

    UI_PrintString("MENU LOCK  # PEAK  EXIT", 0, 118, COLOR_DIM, COLOR_BG, 1);
}

/* ---------- lifecycle ---------- */
static void enter(void)
{
    s_saved_freq = gVfo.freq;
    s_freq       = s_saved_freq;

    s_dbm        = -120;
    s_peak_dbm   = -160;
    s_sunit      = 0;

    s_locked     = false;
    s_tone_on    = true;
    s_peak_hold  = true;
    s_probe_ok   = false;
    s_redraw     = true;
    s_next_tone_ms = 0;

    RADIO_ProbeBegin();
    s_probe_ok = true;

    RADIO_ProbeListen(s_freq);     /* so you can hear the fox */
}

static void leave(void)
{
    RADIO_ProbeListen(0);
    if (s_probe_ok) {
        RADIO_ProbeEnd();
        s_probe_ok = false;
    }
}

/* ---------- keys ---------- */
static AppsResult_t key(KEY_Code_t k)
{
    if (k == KEY_ACT_EXIT)
        return APPS_EXIT;

    if (k == KEY_ACT_MENU) {
        s_locked = !s_locked;
        if (!s_locked)
            s_freq = gVfo.freq;
        RADIO_ProbeListen(s_freq);
        s_redraw = true;
        return APPS_STAY;
    }

    if (k == KEY_STAR) {
        s_tone_on = !s_tone_on;
        s_redraw = true;
        return APPS_STAY;
    }

    if (k == KEY_HASH) {
        s_peak_hold = !s_peak_hold;
        if (s_peak_hold)
            s_peak_dbm = s_dbm;
        s_redraw = true;
        return APPS_STAY;
    }

    if (k == KEY_0) {
        s_peak_dbm = s_dbm;        /* reset peak */
        s_redraw = true;
        return APPS_STAY;
    }

    return APPS_STAY;
}

/* ---------- main loop ---------- */
static AppsResult_t tick(bool full)
{
    if (!s_probe_ok)
        return APPS_STAY;

    /* follow VFO when unlocked */
    if (!s_locked && gVfo.freq != s_freq) {
        s_freq = gVfo.freq;
        RADIO_ProbeListen(s_freq);
        s_redraw = true;
    }

    s_dbm   = read_level(s_freq);
    s_sunit = dbm_to_sunit(s_dbm);

    if (s_peak_hold && s_dbm > s_peak_dbm)
        s_peak_dbm = s_dbm;

    /* rising tone */
    if (s_tone_on && gAppsUptimeMs >= s_next_tone_ms) {
        uint16_t hz = dbm_to_tone(s_dbm);
        RADIO_Beep(hz, TONE_UPDATE_MS / 2);
        s_next_tone_ms = gAppsUptimeMs + TONE_UPDATE_MS;
    }

    if (full || s_redraw) {
        draw_screen(full);
        s_redraw = false;
    } else {
        draw_screen(false);
    }

    return APPS_STAY;
}

USER_APP_RX(
    "FOXHUNT",
    enter,
    key,
    tick,
    leave,
    "MENU  LOCK / FOLLOW VFO\n"
    "*  TONE ON / OFF\n"
    "#  PEAK HOLD ON / OFF\n"
    "0  RESET PEAK\n"
    "EXIT  LEAVE\n"
    "\n"
    "DISTANCE IS ONLY A ROUGH GUESS\n"
    "EXPECT 2X TO 5X ERROR"
);