#include <string.h>

#include "cc1101_calc.h"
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

static int lit_in_column(int x, int y_from, int y_to)
{
    int lit = 0;
    for (int y = y_from; y < y_to; y++) {
        lit += fb_get_pixel(&fb, x, y);
    }
    return lit;
}

/* One frame of a short made-up code: ON/OFF alternating, starting with ON. */
static const uint16_t wave[] = {1050, 350, 350, 1050, 1050, 350, 350, 1050, 350};

static const char *const items[] = {"First", "Second", "Third", "Fourth", "Fifth", "Sixth"};

static spectrum_t spectrum;

static bool tunable(uint32_t hz)
{
    return cc1101_freq_supported(hz);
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
        .capture_freq_hz = 433920000u,
        .frames = 9,
        .decoded = true,
        .code_bits = 24,
        .code = 0xA5C33Cu,
        .clean = true,
        .wave = wave,
        .wave_count = sizeof wave / sizeof wave[0],
        .rssi_dbm = -95,
        .rssi_threshold_dbm = -60,
        .list_title = "MENU",
        .items = items,
        .item_count = 3,
        .cursor = 0,
        .spectrum = &spectrum,
        .message = NULL,
    };
    return view;
}

static void every_screen_draws_something(void)
{
    spectrum_init(&spectrum, 300000000u, 164000000u, 2, tunable, SPECTRUM_NO_DATA);
    for (int screen = UI_SCREEN_IDLE; screen <= UI_SCREEN_LAST; screen++) {
        ui_view_t view = base_view((ui_screen_t)screen);
        ui_draw(&fb, &view);
        CHECK(lit_in_rows(0, 8) > 0);           /* a title */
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

static void waveform_shows_long_and_short_pulses(void)
{
    ui_view_t view = base_view(UI_SCREEN_REVIEW);
    ui_draw(&fb, &view);
    /* The picture sits on line 2 (y 23..30). The frame starts with a long
     * ON pulse (3 T of 17 T in all), so the left edge is lit... */
    CHECK(lit_in_column(0, 23, 30) > 0);
    CHECK(lit_in_column(15, 23, 30) > 0);
    /* ...and the gap after it (1 T) is dark, about 3/17 of the way across. */
    CHECK_EQ(lit_in_column(25, 23, 30), 0);
    /* Its baseline runs the full width. */
    CHECK_EQ(lit_in_rows(30, 31), FB_WIDTH);

    /* No wave, no picture. */
    view.wave = NULL;
    ui_draw(&fb, &view);
    CHECK_EQ(lit_in_rows(23, 31), 0);
}

static void a_waveform_of_tiny_pulses_still_shows_each_one(void)
{
    /* Very short ON pulses in a long frame must not vanish. */
    static uint16_t sparse[41];
    for (int i = 0; i < 41; i++) {
        sparse[i] = (uint16_t)(i % 2 == 0 ? 10 : 5000);
    }
    ui_view_t view = base_view(UI_SCREEN_REVIEW);
    view.wave = sparse;
    view.wave_count = 41;
    ui_draw(&fb, &view);
    int columns_lit = 0;
    for (int x = 0; x < FB_WIDTH; x++) {
        columns_lit += lit_in_column(x, 23, 29) > 0;
    }
    CHECK_EQ(columns_lit, 21); /* one per ON pulse */
}

static void list_highlights_and_scrolls(void)
{
    ui_view_t view = base_view(UI_SCREEN_LIST);
    view.item_count = 6;

    /* The highlighted row is a lit bar: many more pixels than plain text. */
    view.cursor = 0;
    ui_draw(&fb, &view);
    int first_row_selected = lit_in_rows(11, 19);
    view.cursor = 1;
    ui_draw(&fb, &view);
    CHECK(first_row_selected > lit_in_rows(11, 19) * 2);

    /* Moving past the fourth row scrolls: the highlight stays on the last
     * visible row, and an arrow says there is more above. */
    view.cursor = 5;
    ui_draw(&fb, &view);
    int last_row = lit_in_rows(35, 43);
    view.cursor = 4;
    ui_draw(&fb, &view);
    CHECK(last_row > 100);
    CHECK(lit_in_column(FB_WIDTH - 3, 12, 19) > 0); /* "^" */
}

static void scan_draws_bars_and_hatching(void)
{
    spectrum_init(&spectrum, 300000000u, 164000000u, 2, tunable, SPECTRUM_NO_DATA);
    ui_view_t view = base_view(UI_SCREEN_SCAN);

    /* Before any measurement: only the untunable columns are drawn. */
    ui_draw(&fb, &view);
    CHECK_EQ(lit_in_column(10, 11, 36), 0);
    CHECK(lit_in_column(50, 11, 36) > 0); /* ~364 MHz: hatched */

    /* A strong reading draws a taller bar than a weak one. */
    spectrum.level[10] = -100;
    spectrum.level[100] = -40;
    ui_draw(&fb, &view);
    CHECK(lit_in_column(100, 11, 36) > lit_in_column(10, 11, 36));
    CHECK(lit_in_column(10, 11, 36) >= 1);

    /* Readings off the scale stay inside the spectrum area. */
    spectrum.level[20] = 0;
    spectrum.level[21] = -127;
    ui_draw(&fb, &view);
    CHECK_EQ(lit_in_column(20, 11, 36), 25);
    CHECK_EQ(lit_in_column(20, 9, 11), 1); /* just the title rule */

    /* A find gets a marker underneath. */
    CHECK_EQ(lit_in_rows(36, 38), 0);
    spectrum.found = true;
    spectrum.best_column = 100;
    spectrum.best_hz = 433920000u;
    spectrum.best_dbm = -40;
    ui_draw(&fb, &view);
    CHECK(lit_in_column(100, 36, 38) == 2);
}

static void long_text_cannot_overflow(void)
{
    /* Worst-case numbers in every field, and a message far wider than the
     * screen. Nothing to assert: AddressSanitizer fails the run if any
     * snprintf or pixel write goes out of bounds. */
    static const char *const long_items[] = {
        "an item that is much longer than the screen is wide",
        "",
    };
    spectrum_init(&spectrum, 4000000000u, 200000000u, 3, tunable, -2000);
    spectrum.found = true;
    spectrum.best_column = 255;
    spectrum.best_hz = 4294967295u;
    spectrum.best_dbm = -2000000000;
    for (int screen = UI_SCREEN_IDLE; screen <= UI_SCREEN_LAST; screen++) {
        ui_view_t view = base_view((ui_screen_t)screen);
        view.freq_hz = 4294967295u;
        view.capture_freq_hz = 1u;
        view.slot = 4000000000u;
        view.slot_count = 4000000000u;
        view.pulse_count = 65535;
        view.duration_ms = 4294967295u;
        view.frames = 65535;
        view.code_bits = 64;
        view.code = UINT64_MAX;
        view.rssi_dbm = -2000000000;
        view.items = long_items;
        view.item_count = 2;
        view.cursor = 1;
        view.list_title = "A TITLE THAT IS FAR TOO LONG";
        view.message = "a message that is much longer than twenty-one characters";
        ui_draw(&fb, &view);
        view.zoomed = true;
        view.decoded = false;
        ui_draw(&fb, &view);
    }
    CHECK(true);
}

void test_ui(void)
{
    every_screen_draws_something();
    rssi_bar_grows_with_signal();
    message_replaces_the_bottom_line();
    waveform_shows_long_and_short_pulses();
    a_waveform_of_tiny_pulses_still_shows_each_one();
    list_highlights_and_scrolls();
    scan_draws_bars_and_hatching();
    long_text_cannot_overflow();
}
