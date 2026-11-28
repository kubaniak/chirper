#include "cc1101_calc.h"
#include "spectrum.h"
#include "test.h"

static spectrum_t s;

static bool cc1101_tunable(uint32_t hz)
{
    return cc1101_freq_supported(hz);
}

static bool nothing_tunable(uint32_t hz)
{
    (void)hz;
    return false;
}

/* Run one full sweep, answering each measurement with `dbm_for(hz)`. */
static unsigned sweep(int (*dbm_for)(uint32_t hz))
{
    uint32_t sweeps_before = s.sweeps;
    unsigned measured = 0;
    while (s.sweeps == sweeps_before) {
        uint32_t hz = spectrum_next_hz(&s);
        CHECK(cc1101_freq_supported(hz)); /* never asks for the impossible */
        spectrum_record(&s, dbm_for(hz));
        measured++;
    }
    return measured;
}

/* The scene: noise at -100 dBm, Chirper's own constant spur at 432 MHz, and
 * (when `remote_on`) a remote at 433.92 MHz. */
static bool remote_on;

static int scene(uint32_t hz)
{
    if (remote_on && hz > 433500000u && hz < 434400000u) {
        return -40;
    }
    if (hz > 431500000u && hz < 432500000u) {
        return -65;
    }
    return -100;
}

static void plans_the_full_scan(void)
{
    spectrum_init(&s, 300000000u, 164000000u, 2, cc1101_tunable, SPECTRUM_NO_DATA);
    CHECK_EQ(s.column_hz, 1281250u);

    /* The CC1101 cannot tune 348..387 MHz: those columns are marked. */
    CHECK(s.column_tunable[0]);
    CHECK(!s.column_tunable[50]); /* ~364 MHz */
    CHECK(s.column_tunable[127]);
    unsigned untunable = 0;
    for (unsigned col = 0; col < SPECTRUM_COLUMNS; col++) {
        untunable += !s.column_tunable[col];
    }
    CHECK(untunable >= 29 && untunable <= 31); /* 39 MHz / 1.28 MHz */

    /* A sweep measures only the tunable steps, and never outside 300..464. */
    remote_on = false;
    unsigned measured = sweep(scene);
    CHECK(measured > 180 && measured < 200);
    CHECK_EQ(s.level[50], SPECTRUM_NO_DATA);
    CHECK_EQ(s.level[0], -100);
}

static void ignores_a_constant_spur_and_finds_the_remote(void)
{
    spectrum_init(&s, 300000000u, 164000000u, 2, cc1101_tunable, SPECTRUM_NO_DATA);
    remote_on = false;
    for (int i = 0; i < 5; i++) {
        sweep(scene);
    }
    /* The spur is strong, but it is always there: not a find. */
    CHECK(!s.found);

    remote_on = true;
    sweep(scene);
    CHECK(s.found);
    CHECK(s.best_hz > 433500000u && s.best_hz < 434400000u);
    CHECK_EQ(s.best_dbm, -40);
    CHECK(s.best_rise_db >= 50);
    unsigned remote_col = s.best_column;
    CHECK_EQ(s.level[remote_col], -40);

    /* Remote let go: the bar sinks back gradually, the find stays. */
    remote_on = false;
    sweep(scene);
    CHECK_EQ(s.level[remote_col], -40 - SPECTRUM_DECAY_DB);
    for (int i = 0; i < 30; i++) {
        sweep(scene);
    }
    CHECK_EQ(s.level[remote_col], -100);
    CHECK(s.found);
    CHECK(s.best_hz > 433500000u && s.best_hz < 434400000u);
}

static void a_known_background_finds_a_signal_at_once(void)
{
    /* The zoom view starts from the background the wide scan measured, so
     * a remote that is already transmitting is found on the first sweep. */
    spectrum_init(&s, 432640000u, 2560000u, 1, cc1101_tunable, -95);
    CHECK_EQ(s.column_hz, 20000u);
    remote_on = true;
    sweep(scene);
    CHECK(s.found);
    CHECK(s.best_hz > 433500000u && s.best_hz < 434400000u);
}

static void a_held_remote_is_found_when_pressed_again(void)
{
    /* Learning the background from the first sweep means a remote that is
     * already on at the start looks like background... */
    spectrum_init(&s, 300000000u, 164000000u, 2, cc1101_tunable, SPECTRUM_NO_DATA);
    remote_on = true;
    sweep(scene);
    sweep(scene);
    CHECK(!s.found);
    /* ...until it is let go (the background drops at once) and pressed again. */
    remote_on = false;
    sweep(scene);
    remote_on = true;
    sweep(scene);
    CHECK(s.found);
}

static void survives_having_nothing_to_tune(void)
{
    spectrum_init(&s, 500000000u, 100000000u, 1, nothing_tunable, SPECTRUM_NO_DATA);
    CHECK_EQ(spectrum_next_hz(&s), 0);
}

static void column_frequencies(void)
{
    spectrum_init(&s, 300000000u, 164000000u, 2, cc1101_tunable, SPECTRUM_NO_DATA);
    CHECK_EQ(spectrum_column_hz(&s, 0), 300640625u);
    CHECK_EQ(spectrum_background_dbm(&s, 0), SPECTRUM_NO_DATA);
    remote_on = false;
    sweep(scene);
    CHECK_EQ(spectrum_background_dbm(&s, 0), -100);
}

void test_spectrum(void)
{
    plans_the_full_scan();
    ignores_a_constant_spur_and_finds_the_remote();
    a_known_background_finds_a_signal_at_once();
    a_held_remote_is_found_when_pressed_again();
    survives_having_nothing_to_tune();
    column_frequencies();
}
