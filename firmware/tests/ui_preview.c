/*
 * ui_preview - draw Chirper's screens in a terminal, no hardware needed.
 *
 *     ./scripts/test.sh --preview        every screen
 *     ui_preview --font                  every glyph of the font
 *
 * It runs the real ui.c and framebuffer.c, so what you see here is pixel for
 * pixel what the OLED will show. Change a layout in ui.c, re-run, look.
 *
 * Each terminal character shows two pixels stacked vertically, using the
 * Unicode half-block characters, so the 128x64 screen prints as 128x32.
 */
#include <stdio.h>
#include <string.h>

#include "font5x7.h"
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

static void show_screens(void)
{
    ui_view_t view = {
        .freq_hz = 433920000u,
        .slot = 2,
        .slot_count = 8,
        .rssi_threshold_dbm = -60,
    };

    view.screen = UI_SCREEN_IDLE;
    show("IDLE, empty slot", &view);

    view.pulse_count = 213;
    view.duration_ms = 430;
    show("IDLE, slot with a capture", &view);

    view.message = "Duty limit: wait 12s";
    show("IDLE, with a status message", &view);
    view.message = NULL;

    view.screen = UI_SCREEN_LISTEN;
    view.rssi_dbm = -93;
    show("LISTEN, nothing on the air", &view);
    view.rssi_dbm = -48;
    show("LISTEN, remote transmitting nearby", &view);

    view.screen = UI_SCREEN_RECORD;
    show("RECORD", &view);

    view.screen = UI_SCREEN_REVIEW;
    show("REVIEW", &view);

    view.screen = UI_SCREEN_SEND;
    show("SEND", &view);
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
