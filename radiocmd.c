/*
 * RADIOCMD 4.0  (layout fix)
 * Spectrum Analyzer + Signal Meter + Listen
 *
 * Baofeng UV-5R Mini  –  Open Firmware 1.0.26+
 */

#include "app/userapp.h"
#include "app/apps.h"
#include "radio/radio.h"

#include <stdint.h>
#include <stdbool.h>

#define APP_VERSION "4.0"

/* ---------- layout (tight, no overlap) ---------- */
#define GRAPH_X              0
#define GRAPH_Y             30
#define GRAPH_WIDTH        128
#define GRAPH_HEIGHT        42          /* shorter so labels fit cleanly */
#define GRAPH_BOTTOM       (GRAPH_Y + GRAPH_HEIGHT - 1)

#define FREQ_Y              74          /* frequency labels */
#define RSSI_Y              86          /* "RSSI -101dBm S4 PK" */
#define NF_Y                96          /* "NF -117  TH+12" */
#define METER_X              4
#define METER_Y            106
#define METER_WIDTH        120
#define METER_HEIGHT         6
#define HELP_Y             118

#define SPECTRUM_POINTS     64
#define SAMPLE_SETTLE_US  2800
#define SAMPLES_PER_TICK     2

#define RSSI_MIN_DBM      -130
#define RSSI_MAX_DBM       -40

#define CENTER_STEP_MIN   1000

#define NOISE_EMA_SHIFT      4
#define THRESH_STEP_DB       2
#define THRESH_MIN_DB        4
#define THRESH_MAX_DB       30
#define THRESH_DEFAULT_DB   12

static const uint32_t s_spans[] = {
    25000UL, 50000UL, 100000UL, 200000UL, 500000UL, 1000000UL
};
#define SPAN_COUNT 6

/* ---------- state ---------- */
static int16_t  s_bins[SPECTRUM_POINTS];
static int16_t  s_peaks[SPECTRUM_POINTS];

static uint32_t s_center;
static uint32_t s_saved_frequency;
static uint32_t s_start;
static uint32_t s_end;

static uint8_t  s_sample;
static uint8_t  s_span_index;

static int16_t  s_current_dbm;
static int16_t  s_meter_peak_dbm;
static int16_t  s_noise_floor;
static int16_t  s_threshold_db;

static uint8_t  s_peak_index;
static int16_t  s_peak_dbm;
static uint32_t s_peak_freq;

static uint32_t s_listen_freq;
static int16_t  s_listen_dbm;

static bool     s_manual;
static bool     s_peak_hold;
static bool     s_capture;
static bool     s_listening;
static bool     s_probe_started;
static bool     s_meter_dirty;
static bool     s_layout_dirty;
static bool     s_markers_dirty;

/* ---------- helpers ---------- */
static void update_range(void)
{
    uint32_t half = s_spans[s_span_index] / 2;
    s_start = s_center - half;
    s_end   = s_center + half;
}

static void reset_sweep(void)
{
    s_sample = 0;
}

static void reset_peak_hold(void)
{
    for (uint8_t i = 0; i < SPECTRUM_POINTS; i++)
        s_peaks[i] = -160;
    s_meter_peak_dbm = -160;
    s_meter_dirty = true;
}

static int16_t read_rssi(uint32_t frequency)
{
    uint16_t raw = RADIO_ProbeRssi(frequency, SAMPLE_SETTLE_US);
    return (int16_t)(((int32_t)raw / 2) - 160);
}

static uint8_t dbm_to_height(int16_t dbm)
{
    if (dbm <= RSSI_MIN_DBM) return 0;
    if (dbm >= RSSI_MAX_DBM) dbm = RSSI_MAX_DBM;
    int32_t h = ((int32_t)(dbm - RSSI_MIN_DBM) * GRAPH_HEIGHT) /
                (RSSI_MAX_DBM - RSSI_MIN_DBM);
    return (uint8_t)h;
}

static uint8_t dbm_to_sunit(int16_t dbm)
{
    if (dbm < -121) return 0;
    if (dbm >= -73)  return 9;
    int16_t v = (int16_t)((dbm + 127) / 6);
    if (v < 0) v = 0;
    if (v > 9) v = 9;
    return (uint8_t)v;
}

static uint8_t dbm_to_meter(int16_t dbm)
{
    if (dbm <= RSSI_MIN_DBM) return 0;
    if (dbm >= RSSI_MAX_DBM) return METER_WIDTH;
    int32_t w = ((int32_t)(dbm - RSSI_MIN_DBM) * METER_WIDTH) /
                (RSSI_MAX_DBM - RSSI_MIN_DBM);
    return (uint8_t)w;
}

static uint32_t bin_to_freq(uint8_t index)
{
    uint32_t offset = ((uint32_t)(s_end - s_start) * index) /
                      (SPECTRUM_POINTS - 1);
    return s_start + offset;
}

/* ---------- drawing ---------- */
static void draw_grid(void)
{
    ST7735S_FillRect(GRAPH_X, GRAPH_Y, GRAPH_WIDTH, GRAPH_HEIGHT, COLOR_BG);

    for (uint8_t i = 1; i < 4; i++) {
        uint8_t y = (uint8_t)(GRAPH_Y + (GRAPH_HEIGHT * i) / 4);
        ST7735S_FillRect(0, y, GRAPH_WIDTH, 1, COLOR_FAINT);
    }
}

static void draw_frequency_markers(void)
{
    char low[12], mid[12], high[12];

    APPS_FormatMhz(low,  s_start);
    APPS_FormatMhz(mid,  s_center);
    APPS_FormatMhz(high, s_end);

    /* clear the whole frequency line first so nothing overlaps */
    ST7735S_FillRect(0, FREQ_Y, 128, 10, COLOR_BG);

    UI_PrintString(low,   0, FREQ_Y, COLOR_DIM,  COLOR_BG, 1);
    UI_PrintString(mid,  44, FREQ_Y, COLOR_TEXT, COLOR_BG, 1);
    UI_PrintString(high, 88, FREQ_Y, COLOR_DIM,  COLOR_BG, 1);
}

static void draw_layout(void)
{
    char line[22];
    char *p;
    char frequency[12];

    Clear("RADIOCMD 4.0",
          s_listening ? "LISTEN" :
          s_manual    ? "MAN"    : "AUTO");

    APPS_FormatMhz(frequency, s_center);

    p = line;
    p = Put(p, "CTR ");
    p = Put(p, frequency);
    *p = '\0';
    UI_PrintString(line, 0, 12, COLOR_TEXT, COLOR_BG, 1);

    p = line;
    p = Put(p, "SPAN ");
    p = PutInt(p, (int)(s_spans[s_span_index] / 100));
    p = Put(p, "K  TH+");
    p = PutInt(p, s_threshold_db);
    *p = '\0';
    UI_PrintString(line, 0, 21, COLOR_INFO, COLOR_BG, 1);

    draw_grid();
    draw_frequency_markers();

    /* short help that always fits */
    UI_PrintString("UP/DN SPAN  4/6 TUNE  *PK", 0, HELP_Y, COLOR_DIM, COLOR_BG, 1);

    s_meter_dirty   = true;
    s_layout_dirty  = false;
    s_markers_dirty = true;
}

static void draw_column(uint8_t index, int16_t dbm)
{
    uint8_t x = (uint8_t)(index * 2);
    uint8_t height, peak_height, y;

    ST7735S_FillRect(x, GRAPH_Y, 2, GRAPH_HEIGHT, COLOR_BG);

    for (uint8_t i = 1; i < 4; i++) {
        y = (uint8_t)(GRAPH_Y + (GRAPH_HEIGHT * i) / 4);
        ST7735S_FillRect(x, y, 2, 1, COLOR_FAINT);
    }

    if ((x % 16) == 0)
        ST7735S_FillRect(x, GRAPH_Y, 1, GRAPH_HEIGHT, COLOR_FAINT);

    height = dbm_to_height(dbm);
    if (height > 0)
        ST7735S_FillRect(x, (uint8_t)(GRAPH_BOTTOM - height + 1),
                         2, height, COLOR_RX);

    if (s_peak_hold) {
        peak_height = dbm_to_height(s_peaks[index]);
        if (peak_height > 0)
            ST7735S_FillRect(x, (uint8_t)(GRAPH_BOTTOM - peak_height + 1),
                             2, 1, COLOR_WARN);
    }
}

static void draw_peak_marker(void)
{
    if (s_peak_index >= SPECTRUM_POINTS)
        return;

    uint8_t x = (uint8_t)(s_peak_index * 2);
    ST7735S_FillRect(x, GRAPH_Y, 1, GRAPH_HEIGHT, COLOR_ACCENT);
}

static void draw_threshold_line(void)
{
    int16_t thresh = s_noise_floor + s_threshold_db;
    uint8_t h = dbm_to_height(thresh);
    if (h == 0 || h >= GRAPH_HEIGHT)
        return;

    uint8_t y = (uint8_t)(GRAPH_BOTTOM - h);
    ST7735S_FillRect(0, y, GRAPH_WIDTH, 1, COLOR_WARN);
}

static void draw_meter(void)
{
    char line[22];
    char *p;
    uint8_t width, s_unit, peak_width;
    uint16_t peak_x;
    int16_t shown = s_listening ? s_listen_dbm : s_current_dbm;

    if (!s_meter_dirty)
        return;

    /* clear the three lines we own so nothing bleeds */
    ST7735S_FillRect(0, RSSI_Y, 128, 20, COLOR_BG);

    s_unit = dbm_to_sunit(shown);

    p = line;
    if (s_listening) {
        p = Put(p, "LIS ");
        p = PutInt(p, shown);
        p = Put(p, "dBm S");
        p = PutInt(p, s_unit);
    } else {
        p = Put(p, "RSSI ");
        p = PutInt(p, shown);
        p = Put(p, "dBm S");
        p = PutInt(p, s_unit);
        if (s_peak_hold) p = Put(p, " PK");
        if (s_capture)   p = Put(p, " CAP");
    }
    *p = '\0';
    UI_PrintString(line, 0, RSSI_Y, COLOR_TEXT, COLOR_BG, 1);

    p = line;
    p = Put(p, "NF ");
    p = PutInt(p, s_noise_floor);
    p = Put(p, "  TH+");
    p = PutInt(p, s_threshold_db);
    *p = '\0';
    UI_PrintString(line, 0, NF_Y, COLOR_DIM, COLOR_BG, 1);

    /* meter bar */
    ST7735S_FillRect(METER_X, METER_Y, METER_WIDTH, METER_HEIGHT, COLOR_FAINT);

    width = dbm_to_meter(shown);
    if (width > 0)
        ST7735S_FillRect(METER_X, METER_Y, width, METER_HEIGHT, COLOR_RX);

    if (s_peak_hold && s_meter_peak_dbm > RSSI_MIN_DBM) {
        peak_width = dbm_to_meter(s_meter_peak_dbm);
        peak_x = METER_X + peak_width;
        if (peak_x >= METER_X + METER_WIDTH)
            peak_x = METER_X + METER_WIDTH - 2;
        ST7735S_FillRect((uint8_t)peak_x, (uint8_t)(METER_Y - 1),
                         2, (uint8_t)(METER_HEIGHT + 2), COLOR_WARN);
    }

    s_meter_dirty = false;
}

/* ---------- spectrum scan ---------- */
static void update_noise_floor(void)
{
    int32_t sum = 0;
    uint8_t count = 0;
    int16_t sorted[SPECTRUM_POINTS];

    for (uint8_t i = 0; i < SPECTRUM_POINTS; i++)
        sorted[i] = s_bins[i];

    for (uint8_t i = 0; i < SPECTRUM_POINTS / 2; i++) {
        for (uint8_t j = i + 1; j < SPECTRUM_POINTS; j++) {
            if (sorted[j] < sorted[i]) {
                int16_t t = sorted[i];
                sorted[i] = sorted[j];
                sorted[j] = t;
            }
        }
        sum += sorted[i];
        count++;
    }

    if (count == 0)
        return;

    int16_t avg = (int16_t)(sum / count);
    s_noise_floor += (avg - s_noise_floor) >> NOISE_EMA_SHIFT;
}

static void finish_sweep(void)
{
    s_peak_dbm   = -160;
    s_peak_index = 0;

    for (uint8_t i = 0; i < SPECTRUM_POINTS; i++) {
        if (s_bins[i] > s_peak_dbm) {
            s_peak_dbm   = s_bins[i];
            s_peak_index = i;
        }
    }
    s_peak_freq = bin_to_freq(s_peak_index);

    update_noise_floor();

    s_current_dbm = read_rssi(s_center);
    if (s_peak_hold && s_current_dbm > s_meter_peak_dbm)
        s_meter_peak_dbm = s_current_dbm;

    s_meter_dirty   = true;
    s_markers_dirty = true;

    if (s_capture && !s_listening) {
        int16_t thresh = s_noise_floor + s_threshold_db;
        if (s_peak_dbm >= thresh)
            s_listen_freq = s_peak_freq;
    }

    s_sample = 0;
}

static void scan_one_point(void)
{
    uint8_t index = s_sample;
    uint32_t offset = ((uint32_t)(s_end - s_start) * index) /
                      (SPECTRUM_POINTS - 1);
    uint32_t frequency = s_start + offset;

    int16_t dbm = read_rssi(frequency);
    s_bins[index] = dbm;

    if (s_peak_hold && dbm > s_peaks[index])
        s_peaks[index] = dbm;

    draw_column(index, dbm);

    s_sample++;
    if (s_sample >= SPECTRUM_POINTS)
        finish_sweep();
}

/* ---------- controls ---------- */
static void change_span(int direction)
{
    if (direction > 0) {
        if (s_span_index < SPAN_COUNT - 1) s_span_index++;
    } else {
        if (s_span_index > 0) s_span_index--;
    }
    update_range();
    reset_sweep();
    reset_peak_hold();
    s_layout_dirty = true;
}

static void move_center(int direction)
{
    uint32_t step = s_spans[s_span_index] / 8;
    if (step < CENTER_STEP_MIN) step = CENTER_STEP_MIN;

    if (direction < 0) {
        if (s_center > step) s_center -= step;
    } else {
        s_center += step;
    }

    s_manual = true;
    update_range();
    reset_sweep();
    reset_peak_hold();
    s_layout_dirty = true;
}

static void enable_auto(void)
{
    s_manual = false;
    s_center = s_saved_frequency;
    update_range();
    reset_sweep();
    reset_peak_hold();
    s_layout_dirty = true;
}

static void change_threshold(int direction)
{
    if (direction > 0) {
        if (s_threshold_db < THRESH_MAX_DB)
            s_threshold_db += THRESH_STEP_DB;
    } else {
        if (s_threshold_db > THRESH_MIN_DB)
            s_threshold_db -= THRESH_STEP_DB;
    }
    s_layout_dirty = true;
    s_meter_dirty  = true;
}

static void start_listen(void)
{
    if (s_listening) return;

    if (s_capture && s_listen_freq != 0)
        ; /* keep captured */
    else if (s_peak_dbm > s_noise_floor + s_threshold_db)
        s_listen_freq = s_peak_freq;
    else
        s_listen_freq = s_center;

    RADIO_ProbeListen(s_listen_freq);
    s_listening    = true;
    s_layout_dirty = true;
    s_meter_dirty  = true;
}

static void stop_listen(void)
{
    if (!s_listening) return;
    RADIO_ProbeListen(0);
    s_listening    = false;
    reset_sweep();
    s_layout_dirty = true;
    s_meter_dirty  = true;
}

/* ---------- lifecycle ---------- */
static void enter(void)
{
    uint8_t i;

    s_saved_frequency = gVfo.freq;
    s_center          = s_saved_frequency;
    s_span_index      = 2;

    s_manual    = false;
    s_peak_hold = true;
    s_capture   = false;
    s_listening = false;

    s_current_dbm    = -160;
    s_meter_peak_dbm = -160;
    s_noise_floor    = -120;
    s_threshold_db   = THRESH_DEFAULT_DB;
    s_peak_dbm       = -160;
    s_peak_index     = 0;
    s_listen_freq    = 0;
    s_listen_dbm     = -160;

    s_sample        = 0;
    s_probe_started = false;
    s_meter_dirty   = true;
    s_layout_dirty  = true;
    s_markers_dirty = true;

    for (i = 0; i < SPECTRUM_POINTS; i++) {
        s_bins[i]  = -160;
        s_peaks[i] = -160;
    }

    update_range();
    RADIO_ProbeBegin();
    s_probe_started = true;
}

static void leave(void)
{
    if (s_listening)
        RADIO_ProbeListen(0);
    if (s_probe_started) {
        RADIO_ProbeEnd();
        s_probe_started = false;
    }
}

/* ---------- keys ---------- */
static AppsResult_t key(KEY_Code_t k)
{
    if (k == KEY_ACT_EXIT)
        return APPS_EXIT;

    if (k == KEY_ACT_MENU) {
        if (s_listening) stop_listen();
        else             start_listen();
        return APPS_STAY;
    }

    if (s_listening) {
        if (k == KEY_0) stop_listen();
        return APPS_STAY;
    }

    if (k == KEY_ACT_UP)   { change_span(1);   return APPS_STAY; }
    if (k == KEY_ACT_DOWN) { change_span(-1);  return APPS_STAY; }
    if (k == KEY_4)        { move_center(-1);  return APPS_STAY; }
    if (k == KEY_6)        { move_center(1);   return APPS_STAY; }
    if (k == KEY_0)        { enable_auto();    return APPS_STAY; }
    if (k == KEY_STAR) {
        s_peak_hold = !s_peak_hold;
        if (s_peak_hold) reset_peak_hold();
        s_meter_dirty = true;
        return APPS_STAY;
    }
    if (k == KEY_HASH) {
        reset_peak_hold();
        s_capture = false;
        return APPS_STAY;
    }
    if (k == KEY_1) { change_threshold(-1); return APPS_STAY; }
    if (k == KEY_3) { change_threshold(1);  return APPS_STAY; }
    if (k == KEY_2) {
        s_capture = !s_capture;
        s_meter_dirty = true;
        return APPS_STAY;
    }
    if (k == KEY_5) {
        if (s_peak_dbm > -140) {
            s_center = s_peak_freq;
            s_manual = true;
            update_range();
            reset_sweep();
            reset_peak_hold();
            s_layout_dirty = true;
        }
        return APPS_STAY;
    }

    return APPS_STAY;
}

/* ---------- tick ---------- */
static AppsResult_t tick(bool full)
{
    if (!s_probe_started)
        return APPS_STAY;

    if (full || s_layout_dirty)
        draw_layout();

    if (s_listening) {
        int16_t lvl = (int16_t)((RADIO_ProbeLevel() / 2) - 160);
        if (lvl != s_listen_dbm) {
            s_listen_dbm  = lvl;
            s_meter_dirty = true;
        }
        draw_meter();
        return APPS_STAY;
    }

    if (!s_manual && gVfo.freq != s_center) {
        s_center = gVfo.freq;
        update_range();
        reset_sweep();
        reset_peak_hold();
        draw_layout();
    }

    for (uint8_t i = 0; i < SAMPLES_PER_TICK; i++)
        scan_one_point();

    if (s_markers_dirty) {
        draw_peak_marker();
        draw_threshold_line();
        s_markers_dirty = false;
    }

    draw_meter();
    return APPS_STAY;
}

USER_APP_RX(
    "RADIOCMD",
    enter,
    key,
    tick,
    leave,
    "MENU  LISTEN / RESUME\n"
    "UP/DN  CHANGE SPAN\n"
    "4/6  MOVE CENTER\n"
    "0  AUTO CENTER\n"
    "1/3  THRESHOLD - / +\n"
    "2  CAPTURE ON/OFF\n"
    "5  JUMP TO PEAK\n"
    "*  PEAK HOLD\n"
    "#  CLEAR PEAK + CAP\n"
    "EXIT  LEAVE"
);