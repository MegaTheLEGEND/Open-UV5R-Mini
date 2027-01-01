/*
 * FREQ HUNT 4.2 (subtle redraws)
 * Modes: SCAN | TRACK | HUNT | CLOSE | LISTEN
 * Reference: Nagoya NA-773 collapsed to 6.2 in, GMRS 462-467 MHz
 *
 * Baofeng UV-5R Mini  –  Open Firmware 1.0.26+
 */

#include "app/userapp.h"
#include "app/apps.h"
#include "radio/radio.h"

#include <stdint.h>
#include <stdbool.h>

#define APP_VERSION "4.2"

/* ---------- layout (tight, no overlap) ---------- */
#define GRAPH_X              0
#define GRAPH_Y             30
#define GRAPH_WIDTH        128
#define GRAPH_HEIGHT        42
#define GRAPH_BOTTOM       (GRAPH_Y + GRAPH_HEIGHT - 1)

#define FREQ_Y              74
#define RSSI_Y              86
#define NF_Y                96
#define METER_X              4
#define METER_Y            106
#define METER_WIDTH        120
#define METER_HEIGHT         6
#define HELP_Y             118

#define SPECTRUM_POINTS     64
#define HIST_LEN            16
#define EDIT_MAX_LEN         9
#define SAMPLE_SETTLE_SCAN  2800u
#define SAMPLE_SETTLE_HUNT  1800u
#define SAMPLES_PER_TICK     2

#define RSSI_MIN_DBM      -130
#define RSSI_MAX_DBM       -40
#define CLOSE_MIN_DBM      -100
#define CLOSE_MAX_DBM       -20
#define CLOSE_PAD_DB         10
#define REDRAW_DELTA_DB       3
#define TONE_FLOOR_DBM     -115

#define TONE_MIN_HZ        400u
#define TONE_MAX_HZ       2200u
#define TONE_INTERVAL_MS   320u

#define CENTER_STEP_MIN   1000u
#define NOISE_EMA_SHIFT      4
#define THRESH_STEP_DB       2
#define THRESH_MIN_DB        4
#define THRESH_MAX_DB       30
#define THRESH_DEFAULT_DB   12
#define HUNT_INTERVAL_MS   180u

typedef enum {
    MODE_SCAN = 0,
    MODE_TRACK,
    MODE_HUNT,
    MODE_CLOSE
} AppMode_t;

static const uint32_t s_spans[] = {
    25000UL, 50000UL, 100000UL, 200000UL, 500000UL, 1000000UL
};
#define SPAN_COUNT 6

/* Representative GMRS simplex/repeater-output anchors (10 Hz units) */
static const uint32_t s_gmrs_presets[] = {
    46256250UL, 46267500UL, 46272500UL, 46767500UL
};
#define GMRS_PRESET_COUNT 4

/* ---------- state ---------- */
static AppMode_t   s_mode;
static uint8_t     s_gmrs_idx;

static TextEntry_t s_te;
static char        s_edit_buf[EDIT_MAX_LEN + 1u];
static bool        s_editing;

static int16_t     s_bins[SPECTRUM_POINTS];
static int16_t     s_peaks[SPECTRUM_POINTS];
static int16_t     s_hist[HIST_LEN];
static uint8_t     s_hist_pos;

static uint32_t    s_center;
static uint32_t    s_track_freq;
static uint32_t    s_saved_frequency;
static uint32_t    s_start;
static uint32_t    s_end;

static uint8_t     s_sample;
static uint8_t     s_span_index;

static int16_t     s_current_dbm;
static int16_t     s_drawn_dbm;
static int16_t     s_prev_dbm;
static char        s_drawn_trend;
static int16_t     s_meter_peak_dbm;
static int16_t     s_ref_a_dbm;
static int16_t     s_ref_b_dbm;
static bool        s_has_ref_a;
static int16_t     s_noise_floor;
static int16_t     s_threshold_db;

static uint8_t     s_peak_index;
static int16_t     s_peak_dbm;
static uint32_t    s_peak_freq;

static uint32_t    s_listen_freq;
static int16_t     s_listen_dbm;
static uint32_t    s_next_hunt_ms;
static uint32_t    s_next_tone_ms;

static bool        s_manual;
static bool        s_peak_hold;
static bool        s_auto_hunt;
static bool        s_hunt_tone;
static bool        s_listening;
static bool        s_probe_started;
static bool        s_meter_dirty;
static bool        s_layout_dirty;
static bool        s_hist_dirty;
static bool        s_markers_dirty;

/* ---------- helpers ---------- */
static bool freq_in_api_range(uint32_t f)
{
    return (f >= 1800000u && f <= 66000000u) ||
           (f >= 84000000u && f <= 130000000u);
}

static int16_t abs_diff(int16_t a, int16_t b)
{
    return (a >= b) ? (int16_t)(a - b) : (int16_t)(b - a);
}

static uint32_t parse_edit_freq_10hz(const char *s)
{
    uint32_t mhz = 0;
    uint32_t frac_10hz = 0;
    uint32_t scale = 10000u;
    uint8_t i = 0;

    while (i < 3u && s[i] >= '0' && s[i] <= '9') {
        mhz = mhz * 10u + (uint32_t)(s[i] - '0');
        i++;
    }
    if (i == 0) return 0;

    while (s[i] >= '0' && s[i] <= '9' && scale > 0u) {
        frac_10hz += (uint32_t)(s[i] - '0') * scale;
        scale /= 10u;
        i++;
    }
    return mhz * 100000u + frac_10hz;
}

static int16_t meter_min_dbm(void) { return (s_mode == MODE_CLOSE) ? CLOSE_MIN_DBM : RSSI_MIN_DBM; }
static int16_t meter_max_dbm(void) { return (s_mode == MODE_CLOSE) ? CLOSE_MAX_DBM : RSSI_MAX_DBM; }

static void update_range(void)
{
    uint32_t half = s_spans[s_span_index] / 2;
    s_start = (s_center > half) ? (s_center - half) : 0;
    s_end   = s_center + half;
}

static void reset_sweep(void) { s_sample = 0; }

static void reset_peak_hold(void)
{
    for (uint8_t i = 0; i < SPECTRUM_POINTS; i++)
        s_peaks[i] = -160;
    s_meter_peak_dbm = -160;
    s_meter_dirty = true;
}

static int16_t read_rssi(uint32_t frequency, uint16_t settle_us)
{
    uint16_t raw = RADIO_ProbeRssi(frequency, settle_us);
    return (int16_t)(((int32_t)raw / 2) - 160);
}

static uint8_t dbm_to_height(int16_t dbm)
{
    int16_t lo = meter_min_dbm();
    int16_t hi = meter_max_dbm();
    if (dbm <= lo) return 0;
    if (dbm >= hi) dbm = hi;
    return (uint8_t)(((int32_t)(dbm - lo) * GRAPH_HEIGHT) / (hi - lo));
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
    int16_t lo = meter_min_dbm();
    int16_t hi = meter_max_dbm();
    if (dbm <= lo) return 0;
    if (dbm >= hi) return METER_WIDTH;
    return (uint8_t)(((int32_t)(dbm - lo) * METER_WIDTH) / (hi - lo));
}

static uint32_t bin_to_freq(uint8_t index)
{
    uint32_t offset = ((uint32_t)(s_end - s_start) * index) / (SPECTRUM_POINTS - 1);
    return s_start + offset;
}

static char trend_glyph(int16_t now_dbm, int16_t prev_dbm)
{
    int16_t d = now_dbm - prev_dbm;
    if (d >= 3)  return '^';
    if (d <= -3) return 'v';
    return '=';
}

static uint16_t dbm_to_tone(int16_t dbm)
{
    int16_t lo = meter_min_dbm();
    int16_t hi = meter_max_dbm();
    if (dbm <= lo) return TONE_MIN_HZ;
    if (dbm >= hi) return TONE_MAX_HZ;
    return (uint16_t)(TONE_MIN_HZ +
           ((int32_t)(dbm - lo) * (int32_t)(TONE_MAX_HZ - TONE_MIN_HZ)) / (hi - lo));
}

static void record_history(int16_t dbm)
{
    s_hist[s_hist_pos] = dbm;
    s_hist_pos = (uint8_t)((s_hist_pos + 1) % HIST_LEN);
    s_hist_dirty = true;
}

/* ---------- drawing ---------- */
static const char *mode_tag(void)
{
    if (s_editing)   return TEXT_ModeName(&s_te);
    if (s_listening) return "LISTEN";
    switch (s_mode) {
        case MODE_TRACK: return "TRACK";
        case MODE_HUNT:  return "HUNT";
        case MODE_CLOSE: return "CLOSE";
        default:         return s_manual ? "MAN" : "SCAN";
    }
}

static void draw_grid(void)
{
    ST7735S_FillRect(GRAPH_X, GRAPH_Y, GRAPH_WIDTH, GRAPH_HEIGHT, COLOR_BG);
    for (uint8_t i = 1; i < 4; i++) {
        uint8_t y = (uint8_t)(GRAPH_Y + (GRAPH_HEIGHT * i) / 4);
        ST7735S_FillRect(0, y, GRAPH_WIDTH, 1, COLOR_FAINT);
    }
}

static void draw_hunt_trend_line(void)
{
    char line[24];
    char *p = line;
    char t[2] = { trend_glyph(s_current_dbm, s_prev_dbm), '\0' };

    ST7735S_FillRect(0, 21, 128, 9, COLOR_BG);
    p = Put(p, "TRD ");
    p = Put(p, t);
    p = Put(p, s_hunt_tone ? " TONE" : " MUTE");
    if (s_has_ref_a) {
        p = Put(p, " d");
        p = PutInt(p, (int)(s_ref_b_dbm - s_ref_a_dbm));
    }
    *p = '\0';
    UI_PrintString(line, 0, 21, COLOR_INFO, COLOR_BG, 1);
    s_drawn_trend = t[0];
}

static void draw_hunt_history(void)
{
    draw_grid();
    for (uint8_t i = 0; i < HIST_LEN; i++) {
        uint8_t idx = (uint8_t)((s_hist_pos + i) % HIST_LEN);
        int16_t v = s_hist[idx];
        uint8_t h = dbm_to_height(v);
        uint8_t x = (uint8_t)(i * 8);
        if (h > 0)
            ST7735S_FillRect(x, (uint8_t)(GRAPH_BOTTOM - h + 1), 6, h,
                             (s_mode == MODE_CLOSE) ? COLOR_WARN : COLOR_RX);
    }
    s_hist_dirty = false;
}

static void draw_frequency_markers(void)
{
    char low[12], mid[12], high[12];
    ST7735S_FillRect(0, FREQ_Y, 128, 10, COLOR_BG);

    if (s_mode == MODE_HUNT || s_mode == MODE_CLOSE) {
        APPS_FormatMhz(mid, s_track_freq);
        UI_PrintString("6.2IN GMRS", 0, FREQ_Y, COLOR_DIM, COLOR_BG, 1);
        UI_PrintString(mid, 68, FREQ_Y, COLOR_TEXT, COLOR_BG, 1);
        return;
    }

    APPS_FormatMhz(low,  s_start);
    APPS_FormatMhz(mid,  s_center);
    APPS_FormatMhz(high, s_end);

    UI_PrintString(low,   0, FREQ_Y, COLOR_DIM,  COLOR_BG, 1);
    UI_PrintString(mid,  44, FREQ_Y, COLOR_TEXT, COLOR_BG, 1);
    UI_PrintString(high, 88, FREQ_Y, COLOR_DIM,  COLOR_BG, 1);
}

static void draw_layout(void)
{
    char line[24];
    char *p;
    char frequency[12];

    Clear("FREQ HUNT", mode_tag());
    APPS_FormatMhz(frequency, (s_mode == MODE_SCAN) ? s_center : s_track_freq);

    p = line;
    p = Put(p, (s_mode == MODE_SCAN) ? "CTR " : "TGT ");
    if (s_editing) {
        char te_line[16];
        TEXT_Line(&s_te, te_line, 12u);
        p = Put(p, te_line);
    } else {
        p = Put(p, frequency);
    }
    *p = '\0';
    UI_PrintString(line, 0, 12, s_editing ? COLOR_WARN : COLOR_TEXT, COLOR_BG, 1);

    if (s_mode == MODE_SCAN) {
        p = line;
        p = Put(p, "SPAN ");
        p = PutInt(p, (int)(s_spans[s_span_index] / 100));
        p = Put(p, s_auto_hunt ? "K AUTO-HUNT" : "K MAN-HUNT");
        *p = '\0';
        UI_PrintString(line, 0, 21, COLOR_INFO, COLOR_BG, 1);
        draw_grid();
    } else {
        draw_hunt_trend_line();
        draw_hunt_history();
    }

    draw_frequency_markers();

    if (s_editing)
        UI_PrintString("0-9 *BKSP MENU=OK EXIT", 0, HELP_Y, COLOR_WARN, COLOR_BG, 1);
    else if (s_mode == MODE_SCAN)
        UI_PrintString("5 TYPE 2 AUTO UP/DN SPN", 0, HELP_Y, COLOR_DIM, COLOR_BG, 1);
    else
        UI_PrintString("5 TYPE *TONE 7A 8B 9GMRS", 0, HELP_Y, COLOR_DIM, COLOR_BG, 1);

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
        ST7735S_FillRect(x, (uint8_t)(GRAPH_BOTTOM - height + 1), 2, height, COLOR_RX);

    if (s_peak_hold) {
        peak_height = dbm_to_height(s_peaks[index]);
        if (peak_height > 0)
            ST7735S_FillRect(x, (uint8_t)(GRAPH_BOTTOM - peak_height + 1), 2, 1, COLOR_WARN);
    }
}

static void draw_peak_marker(void)
{
    if (s_peak_index >= SPECTRUM_POINTS) return;
    ST7735S_FillRect((uint8_t)(s_peak_index * 2), GRAPH_Y, 1, GRAPH_HEIGHT, COLOR_ACCENT);
}

static void draw_threshold_line(void)
{
    int16_t thresh = s_noise_floor + s_threshold_db;
    uint8_t h = dbm_to_height(thresh);
    if (h == 0 || h >= GRAPH_HEIGHT) return;
    ST7735S_FillRect(0, (uint8_t)(GRAPH_BOTTOM - h), GRAPH_WIDTH, 1, COLOR_WARN);
}

static void draw_meter(void)
{
    char line[24];
    char *p;
    uint8_t width, s_unit, peak_width;
    uint16_t peak_x;
    int16_t shown = s_listening ? s_listen_dbm : s_current_dbm;

    if (!s_meter_dirty) return;
    ST7735S_FillRect(0, RSSI_Y, 128, 20, COLOR_BG);

    s_unit = dbm_to_sunit(shown);
    p = line;
    p = Put(p, s_listening ? "LIS " : (s_mode == MODE_CLOSE) ? "CLS " : "RSSI ");
    p = PutInt(p, shown);
    p = Put(p, "dBm S");
    p = PutInt(p, s_unit);
    if (!s_listening && s_peak_hold) p = Put(p, " PK");
    *p = '\0';
    UI_PrintString(line, 0, RSSI_Y, COLOR_TEXT, COLOR_BG, 1);

    p = line;
    if (s_mode == MODE_CLOSE) {
        p = Put(p, "PAD -");
        p = PutInt(p, CLOSE_PAD_DB);
        p = Put(p, "dB  PK ");
        p = PutInt(p, s_meter_peak_dbm);
    } else {
        p = Put(p, "NF ");
        p = PutInt(p, s_noise_floor);
        p = Put(p, "  TH+");
        p = PutInt(p, s_threshold_db);
    }
    *p = '\0';
    UI_PrintString(line, 0, NF_Y, COLOR_DIM, COLOR_BG, 1);

    ST7735S_FillRect(METER_X, METER_Y, METER_WIDTH, METER_HEIGHT, COLOR_FAINT);
    width = dbm_to_meter(shown);
    if (width > 0)
        ST7735S_FillRect(METER_X, METER_Y, width, METER_HEIGHT, COLOR_RX);

    if (s_peak_hold && s_meter_peak_dbm > meter_min_dbm()) {
        peak_width = dbm_to_meter(s_meter_peak_dbm);
        peak_x = METER_X + peak_width;
        if (peak_x >= METER_X + METER_WIDTH)
            peak_x = METER_X + METER_WIDTH - 2;
        ST7735S_FillRect((uint8_t)peak_x, (uint8_t)(METER_Y - 1),
                         2, (uint8_t)(METER_HEIGHT + 2), COLOR_WARN);
    }

    s_drawn_dbm   = shown;
    s_meter_dirty = false;
}

/* ---------- spectrum & hunt ---------- */
static void update_noise_floor(void)
{
    int32_t sum = 0;
    uint8_t count = 0;
    int16_t sorted[SPECTRUM_POINTS];

    for (uint8_t i = 0; i < SPECTRUM_POINTS; i++) sorted[i] = s_bins[i];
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
    if (count == 0) return;
    s_noise_floor += ((int16_t)(sum / count) - s_noise_floor) >> NOISE_EMA_SHIFT;
}

static void finish_sweep(void)
{
    s_peak_dbm = -160;
    s_peak_index = 0;
    for (uint8_t i = 0; i < SPECTRUM_POINTS; i++) {
        if (s_bins[i] > s_peak_dbm) {
            s_peak_dbm = s_bins[i];
            s_peak_index = i;
        }
    }
    s_peak_freq = bin_to_freq(s_peak_index);
    update_noise_floor();

    s_prev_dbm = s_current_dbm;
    s_current_dbm = read_rssi(s_center, SAMPLE_SETTLE_SCAN);
    if (s_peak_hold && s_current_dbm > s_meter_peak_dbm)
        s_meter_peak_dbm = s_current_dbm;

    if (abs_diff(s_current_dbm, s_drawn_dbm) >= REDRAW_DELTA_DB)
        s_meter_dirty = true;
    s_markers_dirty = true;

    if (s_auto_hunt && !s_listening && s_peak_dbm >= (s_noise_floor + s_threshold_db)) {
        s_track_freq = s_peak_freq;
        s_mode = MODE_HUNT;
        s_layout_dirty = true;
    }

    s_sample = 0;
}

static void scan_one_point(void)
{
    uint8_t index = s_sample;
    uint32_t frequency = bin_to_freq(index);
    int16_t dbm = read_rssi(frequency, SAMPLE_SETTLE_SCAN);

    s_bins[index] = dbm;
    if (s_peak_hold && dbm > s_peaks[index])
        s_peaks[index] = dbm;

    draw_column(index, dbm);
    s_sample++;
    if (s_sample >= SPECTRUM_POINTS)
        finish_sweep();
}

static void hunt_sample_tick(void)
{
    uint16_t settle = (s_mode == MODE_HUNT) ? SAMPLE_SETTLE_HUNT : SAMPLE_SETTLE_SCAN;
    int16_t dbm = read_rssi(s_track_freq, settle);
    if (s_mode == MODE_CLOSE)
        dbm = (int16_t)(dbm - CLOSE_PAD_DB);

    s_prev_dbm = s_current_dbm;
    s_current_dbm = dbm;
    record_history(dbm);

    if (s_peak_hold && dbm > s_meter_peak_dbm) {
        s_meter_peak_dbm = dbm;
        s_meter_dirty = true;
    }

    if (abs_diff(dbm, s_drawn_dbm) >= REDRAW_DELTA_DB)
        s_meter_dirty = true;

    if (trend_glyph(s_current_dbm, s_prev_dbm) != s_drawn_trend)
        draw_hunt_trend_line();

    if (s_hunt_tone && dbm >= TONE_FLOOR_DBM && gAppsUptimeMs >= s_next_tone_ms) {
        RADIO_Beep(dbm_to_tone(dbm), 80u);
        s_next_tone_ms = gAppsUptimeMs + TONE_INTERVAL_MS;
    }
}

/* ---------- controls ---------- */
static void start_listen(void)
{
    if (s_listening) return;
    s_listen_freq = (s_mode == MODE_SCAN) ? ((s_peak_freq != 0) ? s_peak_freq : s_center)
                                          : s_track_freq;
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

static void cycle_mode(void)
{
    stop_listen();
    s_mode = (AppMode_t)((s_mode + 1) % 4);
    if (s_mode != MODE_SCAN && s_track_freq == 0)
        s_track_freq = (s_peak_freq != 0) ? s_peak_freq : s_center;
    reset_sweep();
    s_layout_dirty = true;
    s_meter_dirty  = true;
}

static void change_span(int direction)
{
    if (direction > 0 && s_span_index < SPAN_COUNT - 1) s_span_index++;
    else if (direction < 0 && s_span_index > 0)          s_span_index--;
    update_range();
    reset_sweep();
    reset_peak_hold();
    s_layout_dirty = true;
}

static void move_center(int direction)
{
    uint32_t step = s_spans[s_span_index] / 8;
    if (step < CENTER_STEP_MIN) step = CENTER_STEP_MIN;

    if (s_mode == MODE_SCAN) {
        s_center = (direction < 0 && s_center > step) ? (s_center - step) : (s_center + step);
        s_manual = true;
        update_range();
        reset_sweep();
        reset_peak_hold();
    } else {
        s_track_freq = (direction < 0 && s_track_freq > step) ? (s_track_freq - step) : (s_track_freq + step);
        if (s_listening) RADIO_ProbeListen(s_track_freq);
    }
    s_layout_dirty = true;
}

static void change_threshold(int direction)
{
    if (direction > 0 && s_threshold_db < THRESH_MAX_DB)      s_threshold_db += THRESH_STEP_DB;
    else if (direction < 0 && s_threshold_db > THRESH_MIN_DB) s_threshold_db -= THRESH_STEP_DB;
    s_layout_dirty = true;
    s_meter_dirty  = true;
}

static void begin_edit(void)
{
    stop_listen();
    s_edit_buf[0] = '\0';
    TEXT_Start(&s_te, s_edit_buf, EDIT_MAX_LEN, TEXT_NAME);
    s_editing = true;
    s_layout_dirty = true;
}

static void end_edit(bool save)
{
    if (save) {
        uint32_t f = parse_edit_freq_10hz(s_edit_buf);
        if (freq_in_api_range(f)) {
            if (s_mode == MODE_SCAN) {
                s_center = f;
                s_manual = true;
                update_range();
                reset_sweep();
                reset_peak_hold();
            }
            s_track_freq = f;
        }
    }
    TEXT_End();
    s_editing = false;
    s_layout_dirty = true;
}

/* ---------- lifecycle ---------- */
static void enter(void)
{
    s_saved_frequency = APP_Vfo()->freq;
    s_center          = s_saved_frequency;
    s_track_freq      = s_saved_frequency;
    s_span_index      = 2;
    s_mode            = MODE_SCAN;
    s_gmrs_idx        = 0;

    s_editing = false;
    s_manual = false;
    s_peak_hold = true;
    s_auto_hunt = false;
    s_hunt_tone = true;
    s_listening = false;
    s_has_ref_a = false;

    s_current_dbm = -160;
    s_drawn_dbm = -160;
    s_prev_dbm = -160;
    s_drawn_trend = '=';
    s_meter_peak_dbm = -160;
    s_noise_floor = -120;
    s_threshold_db = THRESH_DEFAULT_DB;
    s_peak_dbm = -160;
    s_peak_index = 0;
    s_peak_freq = 0;
    s_listen_freq = 0;
    s_listen_dbm = -160;
    s_hist_pos = 0;
    s_next_hunt_ms = 0;
    s_next_tone_ms = 0;

    for (uint8_t i = 0; i < SPECTRUM_POINTS; i++) {
        s_bins[i] = -160;
        s_peaks[i] = -160;
    }
    for (uint8_t i = 0; i < HIST_LEN; i++) s_hist[i] = -160;

    update_range();
    APP_HoldSaves(true);
    RADIO_ProbeBegin();
    s_probe_started = true;
    s_layout_dirty  = true;
    s_hist_dirty    = false;
    s_meter_dirty   = true;
}

static void leave(void)
{
    if (s_editing) {
        TEXT_End();
        s_editing = false;
    }
    stop_listen();
    if (s_probe_started) {
        RADIO_ProbeEnd();
        s_probe_started = false;
    }
    APP_HoldSaves(false);
    if (freq_in_api_range(s_track_freq))
        (void)APP_TuneFreq(s_track_freq);
}

/* ---------- keys ---------- */
static AppsResult_t key(KEY_Code_t k)
{
    if (s_editing) {
        TextResult_t r = TEXT_Key(&s_te, k, SYSTEM_Ms());
        if (r == TEXT_DONE)        end_edit(true);
        else if (r == TEXT_CANCEL) end_edit(false);
        else                       s_layout_dirty = true;
        return APPS_STAY;
    }

    if (k == KEY_ACT_EXIT) return APPS_EXIT;
    if (k == KEY_5)        { begin_edit(); return APPS_STAY; }
    if (k == KEY_ACT_MENU) {
        if (s_listening) stop_listen();
        else             cycle_mode();
        return APPS_STAY;
    }
    if (k == KEY_0) {
        if (s_listening) stop_listen();
        else             start_listen();
        return APPS_STAY;
    }

    if (s_mode == MODE_SCAN) {
        if (k == KEY_ACT_UP)   { change_span(1);  return APPS_STAY; }
        if (k == KEY_ACT_DOWN) { change_span(-1); return APPS_STAY; }
        if (k == KEY_4)        { move_center(-1); return APPS_STAY; }
        if (k == KEY_6)        { move_center(1);  return APPS_STAY; }
        if (k == KEY_1)        { change_threshold(-1); return APPS_STAY; }
        if (k == KEY_3)        { change_threshold(1);  return APPS_STAY; }
        if (k == KEY_2)        { s_auto_hunt = !s_auto_hunt; s_layout_dirty = true; return APPS_STAY; }
        if (k == KEY_STAR) {
            s_peak_hold = !s_peak_hold;
            if (s_peak_hold) reset_peak_hold();
            s_meter_dirty = true;
            return APPS_STAY;
        }
        if (k == KEY_HASH) { reset_peak_hold(); s_auto_hunt = false; return APPS_STAY; }
    } else {
        if (k == KEY_4) { move_center(-1); return APPS_STAY; }
        if (k == KEY_6) { move_center(1);  return APPS_STAY; }
        if (k == KEY_1) { change_threshold(-1); return APPS_STAY; }
        if (k == KEY_3) { change_threshold(1);  return APPS_STAY; }
        if (k == KEY_7) { s_ref_a_dbm = s_current_dbm; s_has_ref_a = true; draw_hunt_trend_line(); return APPS_STAY; }
        if (k == KEY_8) { s_ref_b_dbm = s_current_dbm; draw_hunt_trend_line(); return APPS_STAY; }
        if (k == KEY_9) {
            s_track_freq = s_gmrs_presets[s_gmrs_idx];
            s_gmrs_idx = (uint8_t)((s_gmrs_idx + 1) % GMRS_PRESET_COUNT);
            if (s_listening) RADIO_ProbeListen(s_track_freq);
            s_layout_dirty = true;
            return APPS_STAY;
        }
        if (k == KEY_STAR) { s_hunt_tone = !s_hunt_tone; draw_hunt_trend_line(); return APPS_STAY; }
    }

    return APPS_STAY;
}

/* ---------- tick ---------- */
static AppsResult_t tick(bool full)
{
    if (!s_probe_started) return APPS_STAY;
    if (full || s_layout_dirty) draw_layout();

    if (s_editing) return APPS_STAY;

    if (s_listening) {
        int16_t lvl = (int16_t)((RADIO_ProbeLevel() / 2) - 160);
        if (abs_diff(lvl, s_listen_dbm) >= REDRAW_DELTA_DB) {
            s_listen_dbm  = lvl;
            s_meter_dirty = true;
        }
        draw_meter();
        return APPS_STAY;
    }

    if (s_mode == MODE_SCAN) {
        if (!s_manual && APP_Vfo()->freq != s_center) {
            s_center = APP_Vfo()->freq;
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
    } else if (gAppsUptimeMs >= s_next_hunt_ms) {
        hunt_sample_tick();
        s_next_hunt_ms = gAppsUptimeMs + HUNT_INTERVAL_MS;
        if (s_hist_dirty)
            draw_hunt_history();
    }

    draw_meter();
    return APPS_STAY;
}

USER_APP_RX(
    "FREQ HUNT",
    enter,
    key,
    tick,
    leave,
    "MENU  CYCLE MODE\n"
    "5  TYPE FREQ (MHZ)\n"
    "0  LISTEN / RESUME\n"
    "SCAN: 2 AUTO-HUNT\n"
    "SCAN: UP/DN SPN 4/6 CTR\n"
    "HUNT/CLS: * TONE 7A 8B\n"
    "HUNT/CLS: 9 GMRS\n"
    "EXIT  LEAVE"
);