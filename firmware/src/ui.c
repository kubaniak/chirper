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

/* One line of text plus the terminating '\0'. */
#define LINE_BUF (FB_TEXT_COLUMNS + 1)

static void draw_title(framebuffer_t *fb, const char *title, uint32_t freq_hz)
{
    fb_text(fb, 0, Y_TITLE, title, true);

    /* "433.92MHz", right-aligned. Integer maths only: floating-point printf
     * would drag several KB of library code into the firmware. */
    char freq[LINE_BUF];
    unsigned mhz = (unsigned)(freq_hz / 1000000u);
    unsigned hundredths = (unsigned)((freq_hz % 1000000u) / 10000u);
    snprintf(freq, sizeof freq, "%u.%02uMHz", mhz, hundredths);
    fb_text(fb, FB_WIDTH - (int)strlen(freq) * FB_CHAR_WIDTH, Y_TITLE, freq, true);

    fb_fill_rect(fb, 0, Y_RULE, FB_WIDTH, 1, true);
}

/* "212 pulses, 430 ms" */
static void draw_capture_summary(framebuffer_t *fb, int y, const ui_view_t *view)
{
    char line[LINE_BUF];
    snprintf(line, sizeof line, "%u pulses, %u ms", (unsigned)view->pulse_count,
             (unsigned)view->duration_ms);
    fb_text(fb, 0, y, line, true);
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
    char line[LINE_BUF];
    draw_title(fb, "CHIRPER", view->freq_hz);

    snprintf(line, sizeof line, "Slot %u of %u", view->slot + 1, view->slot_count);
    fb_text(fb, 0, Y_LINE1, line, true);
    if (view->pulse_count > 0) {
        draw_capture_summary(fb, Y_LINE2, view);
    } else {
        fb_text(fb, 0, Y_LINE2, "(empty)", true);
    }

    fb_text(fb, 0, Y_HINT1, "CAP:record  SEND:play", true);
    fb_text(fb, 0, Y_HINT2, "MENU:next  hold:erase", true);
}

static void draw_listen(framebuffer_t *fb, const ui_view_t *view)
{
    char line[LINE_BUF];
    draw_title(fb, "LISTENING", view->freq_hz);

    fb_text(fb, 0, Y_LINE1, "Hold remote close and", true);
    fb_text(fb, 0, Y_LINE2, "press its button.", true);
    snprintf(line, sizeof line, "Signal %d dBm", view->rssi_dbm);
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

static void draw_review(framebuffer_t *fb, const ui_view_t *view)
{
    char line[LINE_BUF];
    draw_title(fb, "CAPTURED", view->freq_hz);

    draw_capture_summary(fb, Y_LINE1, view);
    snprintf(line, sizeof line, "CAP:  save to slot %u", view->slot + 1);
    fb_text(fb, 0, Y_LINE2, line, true);
    fb_text(fb, 0, Y_LINE3, "SEND: test it", true);
    fb_text(fb, 0, Y_HINT1, "MENU: discard", true);
}

static void draw_send(framebuffer_t *fb, const ui_view_t *view)
{
    draw_title(fb, "SENDING", view->freq_hz);
    draw_capture_summary(fb, Y_LINE1, view);
    fb_text(fb, 0, Y_LINE3, "On air...", true);
}

/* A status message: dark text on a lit bar across the bottom line. */
static void draw_message(framebuffer_t *fb, const char *message)
{
    fb_fill_rect(fb, 0, Y_HINT2 - 1, FB_WIDTH, FB_CHAR_HEIGHT + 1, true);
    fb_text(fb, 1, Y_HINT2, message, false);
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
