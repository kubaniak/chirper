#include <string.h>

#include "test.h"
#include "ui.h"

static framebuffer_t fb;

static int lit_in_rows(int y_from, int y_to)
{
    int lit = 0;
    for (int y = y_from; y < y_to; y++) {
        for (int x = 0; x < FB_WIDTH; x++) {
            lit += fb_get_pixel(&fb, x, y);
        }
    }
    return lit;
}

static ui_view_t base_view(ui_screen_t screen)
{
    ui_view_t view = {
        .screen = screen,
        .freq_hz = 433920000u,
        .slot = 2,
        .slot_count = 8,
        .pulse_count = 213,
        .duration_ms = 430,
        .rssi_dbm = -95,
        .rssi_threshold_dbm = -60,
        .message = NULL,
    };
    return view;
}

static void every_screen_draws_something(void)
{
    for (int screen = UI_SCREEN_IDLE; screen <= UI_SCREEN_SEND; screen++) {
        ui_view_t view = base_view((ui_screen_t)screen);
        ui_draw(&fb, &view);
        CHECK(lit_in_rows(0, 8) > 0);   /* a title */
        CHECK_EQ(lit_in_rows(9, 10), FB_WIDTH); /* the rule under it */
        CHECK(lit_in_rows(12, FB_HEIGHT) > 0);  /* some content */
    }
}

static void rssi_bar_grows_with_signal(void)
{
    ui_view_t view = base_view(UI_SCREEN_LISTEN);

    view.rssi_dbm = -95;
    ui_draw(&fb, &view);
    int weak = lit_in_rows(45, 52);

    view.rssi_dbm = -40;
    ui_draw(&fb, &view);
    int strong = lit_in_rows(45, 52);
    CHECK(strong > weak);

    /* Readings off either end of the scale must not draw outside the bar. */
    view.rssi_dbm = 20;
    ui_draw(&fb, &view);
    int maxed = lit_in_rows(45, 52);
    view.rssi_dbm = -20;
    ui_draw(&fb, &view);
    CHECK_EQ(maxed, lit_in_rows(45, 52));

    view.rssi_dbm = -138;
    ui_draw(&fb, &view);
    CHECK(lit_in_rows(45, 52) <= weak);
}

static void message_replaces_the_bottom_line(void)
{
    ui_view_t view = base_view(UI_SCREEN_IDLE);
    ui_draw(&fb, &view);
    int hint = lit_in_rows(54, 64);

    view.message = "Saved to slot 3";
    ui_draw(&fb, &view);
    /* A lit bar with dark text has far more lit pixels than plain text. */
    CHECK(lit_in_rows(54, 64) > hint * 2);
}

static void long_text_cannot_overflow(void)
{
    /* Worst-case numbers in every field, and a message far wider than the
     * screen. Nothing to assert: AddressSanitizer fails the run if any
     * snprintf or pixel write goes out of bounds. */
    for (int screen = UI_SCREEN_IDLE; screen <= UI_SCREEN_SEND; screen++) {
        ui_view_t view = base_view((ui_screen_t)screen);
        view.freq_hz = 4294967295u;
        view.slot = 4000000000u;
        view.slot_count = 4000000000u;
        view.pulse_count = 65535;
        view.duration_ms = 4294967295u;
        view.rssi_dbm = -2000000000;
        view.message = "a message that is much longer than twenty-one characters";
        ui_draw(&fb, &view);
    }
    CHECK(true);
}

void test_ui(void)
{
    every_screen_draws_something();
    rssi_bar_grows_with_signal();
    message_replaces_the_bottom_line();
    long_text_cannot_overflow();
}
