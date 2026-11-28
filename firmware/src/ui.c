#include "ui.h"

#include <stdio.h>
#include <string.h>

#include "ssd1306.h"

/*
 * Screen layout: 21 characters by 6 lines.
 *
 *     y =  0   title bar: screen name left, frequency right
 *     y =  9   horizontal rule
 *     y = 13   line 1  \
 *     y = 23   line 2   } content
 *     y = 33   line 3  /
 *     y = 45   hint 1  \  what the buttons do
 *     y = 55   hint 2  /  (replaced by a status message when there is one)
 */
#define Y_TITLE 0
#define Y_RULE  9
#define Y_LINE1 13
#define Y_LINE2 23
#define Y_LINE3 33
#define Y_HINT1 45
#define Y_HINT2 55

/* The small waveform picture: one text line tall. */
#define WAVE_HEIGHT 8

/* List screens: rows 8 pixels apart, so four fit above the hints. */
#define Y_LIST_FIRST 12
#define LIST_PITCH   8

/* Scan screen: the spectrum, a marker under the strongest signal, a line
 * saying what and where it is, and two lines of hints. */
#define Y_SCAN_TOP       11
#define Y_SCAN_BOTTOM    35
#define Y_SCAN_MARKER    36
#define Y_SCAN_TEXT      39
#define Y_SCAN_HINT1     47
#define SCAN_FLOOR_DBM   (-110) /* bottom of the bar scale */
#define SCAN_CEILING_DBM (-30)  /* top */

/* One line of text plus the terminating '\0'. */
#define LINE_BUF (FB_TEXT_COLUMNS + 1)

void ui_format_mhz(char *buf, unsigned size, uint32_t freq_hz)
{
    /* Integer maths only: floating-point printf would drag several KB of
     * library code into the firmware. */
    unsigned mhz = (unsigned)(freq_hz / 1000000u);
    unsigned hundredths = (unsigned)((freq_hz % 1000000u) / 10000u);
    snprintf(buf, size, "%u.%02uMHz", mhz, hundredths);
}

static void draw_title_text(framebuffer_t *fb, const char *left, const char *right)
{
    fb_text(fb, 0, Y_TITLE, left, true);
    fb_text(fb, FB_WIDTH - (int)strlen(right) * FB_CHAR_WIDTH, Y_TITLE, right, true);
    fb_fill_rect(fb, 0, Y_RULE, FB_WIDTH, 1, true);
}

/* Title left, "433.92MHz" right-aligned. */
static void draw_title(framebuffer_t *fb, const char *title, uint32_t freq_hz)
{
    char freq[LINE_BUF];
    ui_format_mhz(freq, sizeof freq, freq_hz);
    draw_title_text(fb, title, freq);
}

/* The best one-line description of a capture: its code if we could read
 * one, otherwise its size. "Code D4DF18 (24 bit)" or "212 pulses, 430 ms". */
static void draw_capture_summary(framebuffer_t *fb, int y, const ui_view_t *view)
{
    char line[LINE_BUF + 16];
    if (view->decoded && view->code_bits > 0) {
        char hex[17];
        unsigned digits = (view->code_bits + 3u) / 4u;
        snprintf(hex, sizeof hex, "%0*llX", (int)digits, (unsigned long long)view->code);
        snprintf(line, sizeof line, "Code %s (%u bit)", hex, (unsigned)view->code_bits);
        if (strlen(line) > FB_TEXT_COLUMNS) {
            snprintf(line, sizeof line, "Code %s", hex); /* long codes: no room for the count */
        }
    } else {
        snprintf(line, sizeof line, "%u pulses, %u ms", (unsigned)view->pulse_count,
                 (unsigned)view->duration_ms);
    }
    line[FB_TEXT_COLUMNS] = '\0';
    fb_text(fb, 0, y, line, true);
}

/*
 * A tiny picture of one frame, like the analyzer's waveform: each ON pulse is
 * a solid bar, each OFF pulse a gap, scaled so the frame fills the width.
 * At this size a 24-bit frame is about 1.3 pixels per time unit, so short
 * and long pulses are just distinguishable: it is a fingerprint, not a scope.
 */
static void draw_waveform(framebuffer_t *fb, int y, const uint16_t *samples, uint16_t count)
{
    uint64_t total_us = 0;
    for (uint16_t i = 0; i < count; i++) {
        total_us += samples[i];
    }
    if (total_us == 0) {
        return;
    }

    /* Position by the running total, not pulse by pulse, so rounding errors
     * cannot add up across the frame. 64-bit because time x width can
     * exceed 32 bits for a long capture. */
    uint64_t t_us = 0;
    for (uint16_t i = 0; i < count; i++) {
        int x0 = (int)(t_us * FB_WIDTH / total_us);
        t_us += samples[i];
        int x1 = (int)(t_us * FB_WIDTH / total_us);
        if (i % 2u == 0u) {
            if (x1 <= x0) {
                x1 = x0 + 1; /* every ON pulse gets at least one pixel */
            }
            fb_fill_rect(fb, x0, y, x1 - x0, WAVE_HEIGHT - 1, true);
        }
    }
    fb_fill_rect(fb, 0, y + WAVE_HEIGHT - 1, FB_WIDTH, 1, true); /* the baseline */
}

/*
 * A signal-strength bar. Maps -100 dBm (silence) .. -20 dBm (very strong)
 * onto the width of the bar, with a tick mark at the trigger threshold.
 */
static void draw_rssi_bar(framebuffer_t *fb, int y, int rssi_dbm, int threshold_dbm)
{
    const int floor_dbm = -100;
    const int ceiling_dbm = -20;
    const int x = 0, w = FB_WIDTH, h = 7;
    const int inner_w = w - 4;

    int clamped = rssi_dbm;
    if (clamped < floor_dbm) {
        clamped = floor_dbm;
    }
    if (clamped > ceiling_dbm) {
        clamped = ceiling_dbm;
    }
    int fill_w = (clamped - floor_dbm) * inner_w / (ceiling_dbm - floor_dbm);
    int tick_x = x + 2 + (threshold_dbm - floor_dbm) * inner_w / (ceiling_dbm - floor_dbm);

    fb_frame_rect(fb, x, y, w, h);
    fb_fill_rect(fb, x + 2, y + 2, fill_w, h - 4, true);
    fb_fill_rect(fb, tick_x, y - 2, 1, h + 4, true);
}

static void draw_idle(framebuffer_t *fb, const ui_view_t *view)
{
    char line[LINE_BUF + 16];
    draw_title(fb, "CHIRPER", view->freq_hz);

    snprintf(line, sizeof line, "Slot %u of %u", view->slot + 1, view->slot_count);
    if (view->pulse_count > 0 && view->capture_freq_hz != view->freq_hz) {
        /* Recorded on another frequency than the one we are listening on:
         * SEND will use the recorded one, so say which. */
        char freq[LINE_BUF];
        size_t used = strlen(line);
        ui_format_mhz(freq, sizeof freq, view->capture_freq_hz);
        freq[strlen(freq) - 3] = '\0'; /* drop "MHz": "@315.00" */
        snprintf(line + used, sizeof line - used, " @%s", freq);
    }
    line[FB_TEXT_COLUMNS] = '\0';
    fb_text(fb, 0, Y_LINE1, line, true);

    if (view->pulse_count > 0) {
        draw_capture_summary(fb, Y_LINE2, view);
        if (view->wave != NULL) {
            draw_waveform(fb, Y_LINE3, view->wave, view->wave_count);
        }
    } else {
        fb_text(fb, 0, Y_LINE2, "(empty)", true);
    }

    fb_text(fb, 0, Y_HINT1, "CAP:record  SEND:play", true);
    fb_text(fb, 0, Y_HINT2, "MENU:next  hold:menu", true);
}

static void draw_listen(framebuffer_t *fb, const ui_view_t *view)
{
    char line[LINE_BUF + 16];
    draw_title(fb, "LISTENING", view->freq_hz);

    fb_text(fb, 0, Y_LINE1, "Hold remote close and", true);
    fb_text(fb, 0, Y_LINE2, "press its button.", true);
    snprintf(line, sizeof line, "Signal %d dBm", view->rssi_dbm);
    line[FB_TEXT_COLUMNS] = '\0';
    fb_text(fb, 0, Y_LINE3, line, true);
    draw_rssi_bar(fb, Y_HINT1, view->rssi_dbm, view->rssi_threshold_dbm);

    fb_text(fb, 0, Y_HINT2, "MENU:cancel", true);
}

static void draw_record(framebuffer_t *fb, const ui_view_t *view)
{
    draw_title(fb, "RECORDING", view->freq_hz);
    fb_text(fb, 0, Y_LINE1, "Signal found!", true);
    fb_text(fb, 0, Y_LINE2, "Keep holding the", true);
    fb_text(fb, 0, Y_LINE3, "remote's button...", true);
}

/* "10 frames, clean": how many repeats, and how SEND will play them. */
static void draw_replay_line(framebuffer_t *fb, int y, const char *prefix, const ui_view_t *view)
{
    char line[LINE_BUF + 16];
    const char *how = view->clean ? "clean" : "raw";
    if (view->frames > 0) {
        snprintf(line, sizeof line, "%s%u frames, %s", prefix, (unsigned)view->frames, how);
    } else {
        snprintf(line, sizeof line, "%sno frames, %s", prefix, how);
    }
    line[FB_TEXT_COLUMNS] = '\0';
    fb_text(fb, 0, y, line, true);
}

static void draw_review(framebuffer_t *fb, const ui_view_t *view)
{
    char line[LINE_BUF + 16];
    draw_title(fb, "CAPTURED", view->freq_hz);

    draw_capture_summary(fb, Y_LINE1, view);
    if (view->wave != NULL) {
        draw_waveform(fb, Y_LINE2, view->wave, view->wave_count);
    }
    draw_replay_line(fb, Y_LINE3, "", view);

    snprintf(line, sizeof line, "CAP:save to slot %u", view->slot + 1);
    line[FB_TEXT_COLUMNS] = '\0';
    fb_text(fb, 0, Y_HINT1, line, true);
    fb_text(fb, 0, Y_HINT2, "SEND:try MENU:discard", true);
}

static void draw_send(framebuffer_t *fb, const ui_view_t *view)
{
    draw_title(fb, "SENDING", view->freq_hz);
    draw_capture_summary(fb, Y_LINE1, view);
    draw_replay_line(fb, Y_LINE3, "On air: ", view);
}

/*
 * A menu. The highlighted row is drawn in inverse video. With more items
 * than rows, the window scrolls to keep the highlight in view, and small
 * arrows on the right say there is more above or below.
 */
static void draw_list(framebuffer_t *fb, const ui_view_t *view)
{
    char count[LINE_BUF];
    snprintf(count, sizeof count, "%u/%u", view->cursor + 1, view->item_count);
    draw_title_text(fb, view->list_title != NULL ? view->list_title : "", count);

    unsigned first = 0;
    if (view->cursor >= UI_LIST_ROWS) {
        first = view->cursor - UI_LIST_ROWS + 1u;
    }
    for (unsigned row = 0; row < UI_LIST_ROWS; row++) {
        unsigned index = first + row;
        if (index >= view->item_count || view->items == NULL) {
            break;
        }
        int y = Y_LIST_FIRST + (int)row * LIST_PITCH;
        bool selected = index == view->cursor;
        char text[LINE_BUF];
        snprintf(text, sizeof text, "%s", view->items[index]);
        text[FB_TEXT_COLUMNS - 1] = '\0'; /* leave the last column for the arrows */
        if (selected) {
            fb_fill_rect(fb, 0, y - 1, FB_WIDTH - FB_CHAR_WIDTH, LIST_PITCH, true);
        }
        fb_text(fb, 1, y, text, !selected);
    }

    int arrow_x = FB_WIDTH - FB_CHAR_WIDTH + 1;
    if (first > 0) {
        fb_text(fb, arrow_x, Y_LIST_FIRST, "^", true);
    }
    if (first + UI_LIST_ROWS < view->item_count) {
        fb_text(fb, arrow_x, Y_LIST_FIRST + (UI_LIST_ROWS - 1) * LIST_PITCH, "v", true);
    }

    fb_text(fb, 0, Y_HINT1, "MENU:down  SEND:up", true);
    fb_text(fb, 0, Y_HINT2, "CAP:ok hold MENU:back", true);
}

/* Height in pixels of a bar for `dbm`, on the scan screen's scale. */
static int scan_bar_height(int dbm)
{
    const int full = Y_SCAN_BOTTOM - Y_SCAN_TOP + 1;
    if (dbm <= SCAN_FLOOR_DBM) {
        return 1;
    }
    if (dbm >= SCAN_CEILING_DBM) {
        return full;
    }
    int h = (dbm - SCAN_FLOOR_DBM) * full / (SCAN_CEILING_DBM - SCAN_FLOOR_DBM);
    return h < 1 ? 1 : h;
}

/*
 * The band scan: one column per pixel, a bar for the strongest recent
 * signal there. Frequencies the chip cannot tune are hatched. A small
 * triangle under the spectrum marks the strongest signal found.
 */
static void draw_scan(framebuffer_t *fb, const ui_view_t *view)
{
    const spectrum_t *s = view->spectrum;
    char line[LINE_BUF + 16];

    if (s == NULL) {
        return;
    }
    if (view->zoomed) {
        draw_title(fb, "ZOOM", spectrum_column_hz(s, SPECTRUM_COLUMNS / 2u));
    } else {
        char range[LINE_BUF];
        unsigned low = (unsigned)(s->start_hz / 1000000u);
        unsigned high = (unsigned)((s->start_hz + s->column_hz * SPECTRUM_COLUMNS) / 1000000u);
        snprintf(range, sizeof range, "%u-%uMHz", low, high);
        draw_title_text(fb, "SCAN", range);
    }

    for (unsigned col = 0; col < SPECTRUM_COLUMNS; col++) {
        int x = (int)col;
        if (!s->column_tunable[col]) {
            for (int y = Y_SCAN_TOP; y <= Y_SCAN_BOTTOM; y++) {
                if ((x + y) % 4 == 0) {
                    fb_pixel(fb, x, y, true);
                }
            }
            continue;
        }
        if (s->level[col] == SPECTRUM_NO_DATA) {
            continue; /* not measured yet */
        }
        int h = scan_bar_height(s->level[col]);
        fb_fill_rect(fb, x, Y_SCAN_BOTTOM - h + 1, 1, h, true);
    }

    if (s->found) {
        int x = s->best_column;
        fb_pixel(fb, x, Y_SCAN_MARKER, true);
        fb_fill_rect(fb, x - 1, Y_SCAN_MARKER + 1, 3, 1, true);

        char freq[LINE_BUF];
        ui_format_mhz(freq, sizeof freq, s->best_hz);
        snprintf(line, sizeof line, "Peak %s %ddBm", freq, s->best_dbm);
    } else {
        snprintf(line, sizeof line, "Press your remote...");
    }
    line[FB_TEXT_COLUMNS] = '\0';
    fb_text(fb, 0, Y_SCAN_TEXT, line, true);

    if (view->zoomed) {
        fb_text(fb, 0, Y_SCAN_HINT1, "CAP:record SEND:clear", true);
        fb_text(fb, 0, Y_HINT2, "MENU:back to scan", true);
    } else {
        fb_text(fb, 0, Y_SCAN_HINT1, "CAP:zoom  SEND:clear", true);
        fb_text(fb, 0, Y_HINT2, "MENU:exit", true);
    }
}

/* A status message: dark text on a lit bar across the bottom line. */
static void draw_message(framebuffer_t *fb, const char *message)
{
    char line[LINE_BUF];
    snprintf(line, sizeof line, "%s", message);
    fb_fill_rect(fb, 0, Y_HINT2 - 1, FB_WIDTH, FB_CHAR_HEIGHT + 1, true);
    fb_text(fb, 1, Y_HINT2, line, false);
}

void ui_draw(framebuffer_t *fb, const ui_view_t *view)
{
    fb_clear(fb);

    switch (view->screen) {
    case UI_SCREEN_IDLE:
        draw_idle(fb, view);
        break;
    case UI_SCREEN_LISTEN:
        draw_listen(fb, view);
        break;
    case UI_SCREEN_RECORD:
        draw_record(fb, view);
        break;
    case UI_SCREEN_REVIEW:
        draw_review(fb, view);
        break;
    case UI_SCREEN_SEND:
        draw_send(fb, view);
        break;
    case UI_SCREEN_LIST:
        draw_list(fb, view);
        break;
    case UI_SCREEN_SCAN:
        draw_scan(fb, view);
        break;
    }

    if (view->message != NULL) {
        draw_message(fb, view->message);
    }
}

void ui_render(const ui_view_t *view)
{
    static framebuffer_t fb;
    ui_draw(&fb, view);
    ssd1306_flush(&fb);
}
