/*
 * ui_preview - draw Chirper's screens in a terminal, no hardware needed.
 *
 *     ./scripts/test.sh --preview        every screen
 *     ui_preview --font                  every glyph of the font
 *
 * It runs the real ui.c and framebuffer.c, so what you see here is pixel for
 * pixel what the OLED will show. Change a layout in ui.c, re-run, look.
 * The captures and spectra shown are built with the real frames.c, decode.c
 * and spectrum.c from a made-up remote (tests/fixtures.c).
 *
 * Each terminal character shows two pixels stacked vertically, using the
 * Unicode half-block characters, so the 128x64 screen prints as 128x32.
 */
#include <stdio.h>
#include <string.h>

#include "cc1101_calc.h"
#include "decode.h"
#include "fixtures.h"
#include "font5x7.h"
#include "frames.h"
#include "ui.h"

static void print_framebuffer(const framebuffer_t *fb, int width, int height)
{
    for (int y = 0; y < height; y += 2) {
        printf("  |");
        for (int x = 0; x < width; x++) {
            bool top = fb_get_pixel(fb, x, y);
            bool bottom = fb_get_pixel(fb, x, y + 1);
            fputs(top && bottom ? "█" : top ? "▀" : bottom ? "▄" : " ", stdout);
        }
        printf("|\n");
    }
}

static void show(const char *caption, const ui_view_t *view)
{
    static framebuffer_t fb;
    ui_draw(&fb, view);
    printf("\n%s\n", caption);
    print_framebuffer(&fb, FB_WIDTH, FB_HEIGHT);
}

/* Fill in the capture part of a view the way app.c does. */
static void describe(ui_view_t *view, const capture_t *capture)
{
    frames_info_t info;
    decoded_t decoded;
    frames_analyze(capture, &info);
    view->pulse_count = capture->count;
    view->duration_ms = capture_total_us(capture) / 1000u;
    view->capture_freq_hz = capture->freq_hz;
    view->frames = info.frame_count >= 2 ? info.frame_count : 0;
    view->decoded = decode_pwm(capture, &decoded);
    view->code_bits = decoded.bits;
    view->code = decoded.code;
    view->clean = view->decoded;
    view->wave = info.frame_count > 0 ? &capture->samples[info.first_frame.start] : NULL;
    view->wave_count = info.first_frame.count;
}

static bool tunable(uint32_t hz)
{
    return cc1101_freq_supported(hz);
}

/* A made-up scene for the scan: noise, a spur from Chirper's own crystal at
 * 432 MHz, a neighbour's sensor at 868 (out of range) and the remote. */
static int scene(uint32_t hz, bool remote_on, uint32_t remote_hz)
{
    uint32_t distance = hz > remote_hz ? hz - remote_hz : remote_hz - hz;
    if (remote_on && distance < 900000u) {
        return -42 - (int)(distance / 60000u);
    }
    if (hz > 431600000u && hz < 432400000u) {
        return -72;
    }
    return -100 + (int)((hz / 1000003u) % 5u);
}

static void run_sweeps(spectrum_t *s, int sweeps, bool remote_on)
{
    for (int i = 0; i < sweeps; i++) {
        uint32_t sweeps_before = s->sweeps;
        while (s->sweeps == sweeps_before) {
            uint32_t hz = spectrum_next_hz(s);
            spectrum_record(s, scene(hz, remote_on, 433890000u));
        }
    }
}

static void show_screens(void)
{
    static capture_t capture;
    static spectrum_t spectrum;
    ui_view_t view = {
        .freq_hz = 433920000u,
        .slot = 2,
        .slot_count = 8,
        .rssi_threshold_dbm = -60,
    };

    view.screen = UI_SCREEN_IDLE;
    show("IDLE, empty slot", &view);

    remote_spec_t spec = fixture_default();
    fixture_remote(&capture, &spec);
    frames_trim(&capture);
    describe(&view, &capture);
    show("IDLE, slot with a decoded capture", &view);

    view.message = "Duty limit: wait 12s";
    show("IDLE, with a status message", &view);
    view.message = NULL;

    view.freq_hz = 315000000u;
    show("IDLE, listening on 315 MHz, slot recorded on 433.92", &view);
    view.freq_hz = 433920000u;

    view.screen = UI_SCREEN_LISTEN;
    view.rssi_dbm = -93;
    show("LISTEN, nothing on the air", &view);
    view.rssi_dbm = -48;
    show("LISTEN, remote transmitting nearby", &view);

    view.screen = UI_SCREEN_RECORD;
    show("RECORD", &view);

    view.screen = UI_SCREEN_REVIEW;
    show("REVIEW, decoded: SEND plays clean timings", &view);

    /* Something that is not pulse-width code: shown as recorded. */
    capture.count = 0;
    for (int i = 0; i < 151; i++) {
        capture.samples[capture.count++] = (uint16_t)(i % 4 == 3 ? 9000 : 400 + (i % 3) * 400);
    }
    describe(&view, &capture);
    show("REVIEW, not decodable: SEND plays the recording", &view);

    fixture_remote(&capture, &spec);
    frames_trim(&capture);
    describe(&view, &capture);
    view.screen = UI_SCREEN_SEND;
    show("SEND", &view);

    static const char *const menu[] = {
        "Frequency  433.92",
        "Scan 300-464 MHz",
        "Replay: clean",
        "Erase slot 3",
    };
    view.screen = UI_SCREEN_LIST;
    view.list_title = "MENU";
    view.items = menu;
    view.item_count = 4;
    view.cursor = 1;
    show("MENU (hold MENU in IDLE)", &view);

    static const char *const freqs[] = {
        "300.00 MHz   RX only", "303.87 MHz   RX only", "310.00 MHz   RX only",
        "315.00 MHz   RX only", "318.00 MHz   RX only", "390.00 MHz   RX only",
        "418.00 MHz   RX only", "433.42 MHz   TX ok",   "433.92 MHz   TX ok",
        "434.42 MHz   TX ok",   "868.35 MHz   TX ok",   "915.00 MHz   RX only",
    };
    view.list_title = "FREQUENCY";
    view.items = freqs;
    view.item_count = 12;
    view.cursor = 8;
    show("FREQUENCY list (EU build), scrolled", &view);

    view.screen = UI_SCREEN_SCAN;
    view.spectrum = &spectrum;
    view.zoomed = false;
    spectrum_init(&spectrum, 300000000u, 164000000u, 2, tunable, SPECTRUM_NO_DATA);
    run_sweeps(&spectrum, 3, false);
    show("SCAN, nothing transmitting (the spike at 432 MHz is Chirper's own crystal)", &view);
    run_sweeps(&spectrum, 2, true);
    show("SCAN, remote held", &view);

    int background = spectrum_background_dbm(&spectrum, spectrum.best_column);
    spectrum_init(&spectrum, spectrum.best_hz - 1280000u, 2560000u, 1, tunable, background);
    view.zoomed = true;
    run_sweeps(&spectrum, 2, true);
    show("ZOOM, around the strongest signal", &view);
}

static void show_font(void)
{
    static framebuffer_t fb;
    char line[FB_TEXT_COLUMNS + 1];

    fb_clear(&fb);
    int row = 0;
    for (int first = FONT_FIRST_CHAR; first <= FONT_LAST_CHAR; first += FB_TEXT_COLUMNS) {
        int n = 0;
        for (int c = first; c <= FONT_LAST_CHAR && n < FB_TEXT_COLUMNS; c++) {
            line[n++] = (char)c;
        }
        line[n] = '\0';
        fb_text(&fb, 0, row * (FB_CHAR_HEIGHT + 2), line, true);
        row++;
    }
    printf("\nFont, ASCII 32..126\n");
    print_framebuffer(&fb, FB_WIDTH, row * (FB_CHAR_HEIGHT + 2));
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--font") == 0) {
        show_font();
    } else {
        show_screens();
    }
    return 0;
}
