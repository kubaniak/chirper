#include "capture.h"
#include "test.h"

#define MIN_PULSE 60

static capture_t capture;
static capture_builder_t builder;

static void begin(void)
{
    capture_begin(&builder, &capture, 433920000u, MIN_PULSE);
}

static void stores_alternating_pulses(void)
{
    begin();
    CHECK(capture_add(&builder, true, 350));
    CHECK(capture_add(&builder, false, 1050));
    CHECK(capture_add(&builder, true, 1050));

    CHECK_EQ(capture.count, 3);
    CHECK_EQ(capture.samples[0], 350);
    CHECK_EQ(capture.samples[1], 1050);
    CHECK_EQ(capture.samples[2], 1050);
    CHECK_EQ(capture.freq_hz, 433920000u);
    CHECK_EQ(capture_total_us(&capture), 2450);
}

static void skips_everything_before_the_first_real_mark(void)
{
    begin();
    capture_add(&builder, false, 5000); /* silence before the signal */
    capture_add(&builder, true, 20);    /* a noise blip */
    capture_add(&builder, false, 300);
    capture_add(&builder, true, 400); /* the first real pulse */

    CHECK_EQ(capture.count, 1);
    CHECK_EQ(capture.samples[0], 400);
}

static void heals_a_mark_split_by_a_dropout(void)
{
    begin();
    capture_add(&builder, true, 200);
    capture_add(&builder, false, 20); /* dropout shorter than MIN_PULSE */
    capture_add(&builder, true, 180);
    capture_add(&builder, false, 1000);

    CHECK_EQ(capture.count, 2);
    CHECK_EQ(capture.samples[0], 400); /* 200 + 20 + 180 */
    CHECK_EQ(capture.samples[1], 1000);
}

static void heals_a_space_split_by_a_noise_blip(void)
{
    begin();
    capture_add(&builder, true, 400);
    capture_add(&builder, false, 600);
    capture_add(&builder, true, 30); /* blip */
    capture_add(&builder, false, 370);
    capture_add(&builder, true, 400);

    CHECK_EQ(capture.count, 3);
    CHECK_EQ(capture.samples[1], 1000); /* 600 + 30 + 370 */
    CHECK_EQ(capture.samples[2], 400);
}

static void merges_repeated_levels(void)
{
    /* If the interrupt handler misses an edge pair, we are fed the same level
     * twice in a row. It must become one longer pulse, not two. */
    begin();
    capture_add(&builder, true, 300);
    capture_add(&builder, true, 300);
    capture_add(&builder, false, 500);

    CHECK_EQ(capture.count, 2);
    CHECK_EQ(capture.samples[0], 600);
}

static void clips_long_gaps_to_16_bits(void)
{
    begin();
    capture_add(&builder, true, 400);
    capture_add(&builder, false, 200000); /* 200 ms does not fit in 16 bits */
    CHECK_EQ(capture.samples[1], 65535);

    capture_add(&builder, false, 200000); /* extending must clip too, not wrap */
    CHECK_EQ(capture.samples[1], 65535);
}

static void reports_full_without_overflowing(void)
{
    begin();
    for (int i = 0; i < CAPTURE_MAX_SAMPLES; i++) {
        CHECK(capture_add(&builder, i % 2 == 0, 500));
    }
    CHECK_EQ(capture.count, CAPTURE_MAX_SAMPLES);

    /* The last stored sample is a space, so a new mark has nowhere to go. */
    CHECK(!capture_add(&builder, true, 500));
    CHECK_EQ(capture.count, CAPTURE_MAX_SAMPLES);
}

static void finish_trims_noise_and_ends_on_a_mark(void)
{
    begin();
    capture_add(&builder, true, 400);  /* 0 */
    capture_add(&builder, false, 800); /* 1 */
    capture_add(&builder, true, 400);  /* 2  <- last pulse of the real signal */
    capture_add(&builder, false, 900); /* 3  noise from here on */
    capture_add(&builder, true, 70);   /* 4 */
    capture_add(&builder, false, 90);  /* 5 */

    capture_finish(&builder, 4); /* the app saw signal up to sample 3 */
    CHECK_EQ(capture.count, 3);  /* ...and the trailing space is dropped */

    /* Already ends on a mark: nothing more to drop. */
    capture_finish(&builder, 100);
    CHECK_EQ(capture.count, 3);
}

static void finish_handles_an_empty_capture(void)
{
    begin();
    capture_finish(&builder, 10);
    CHECK_EQ(capture.count, 0);
}

/*
 * End to end: synthesize what a common fixed-code remote sends (a sync pulse
 * followed by 24 bits, where a short-long pair is 0 and a long-short pair
 * is 1), sprinkle noise over it, and check the builder recovers the clean
 * signal.
 */
static void recovers_a_noisy_remote_frame(void)
{
    const uint32_t code = 0xA5C33Cu;
    const uint16_t unit = 350;

    begin();
    capture_add(&builder, false, 12345); /* receiver noise before the signal */
    capture_add(&builder, true, 25);
    capture_add(&builder, false, 2000);

    capture_add(&builder, true, unit); /* sync */
    capture_add(&builder, false, 31u * unit);
    for (int bit = 23; bit >= 0; bit--) {
        bool one = (code >> bit) & 1u;
        uint16_t mark = one ? 3 * unit : unit;
        uint16_t space = one ? unit : 3 * unit;
        if (bit == 10) {
            /* Split this mark with a dropout: it must be put back together. */
            capture_add(&builder, true, mark - 150);
            capture_add(&builder, false, 30);
            capture_add(&builder, true, 120);
        } else {
            capture_add(&builder, true, mark);
        }
        capture_add(&builder, false, space);
    }
    capture_finish(&builder, CAPTURE_MAX_SAMPLES);

    /* 2 sync samples + 24 * 2, minus the trailing space. */
    CHECK_EQ(capture.count, 49);
    CHECK_EQ(capture.samples[0], unit);
    CHECK_EQ(capture.samples[1], 31u * unit);

    uint32_t decoded = 0;
    for (int i = 0; i < 24; i++) {
        uint16_t mark = capture.samples[2 + 2 * i];
        CHECK(mark == unit || mark == 3 * unit);
        decoded = (decoded << 1) | (mark == 3 * unit ? 1u : 0u);
    }
    CHECK_EQ(decoded, code);
}

void test_capture(void)
{
    stores_alternating_pulses();
    skips_everything_before_the_first_real_mark();
    heals_a_mark_split_by_a_dropout();
    heals_a_space_split_by_a_noise_blip();
    merges_repeated_levels();
    clips_long_gaps_to_16_bits();
    reports_full_without_overflowing();
    finish_trims_noise_and_ends_on_a_mark();
    finish_handles_an_empty_capture();
    recovers_a_noisy_remote_frame();
}
