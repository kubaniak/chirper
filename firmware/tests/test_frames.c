#include <string.h>

#include "fixtures.h"
#include "frames.h"
#include "test.h"

static capture_t capture;

static void finds_the_time_unit(void)
{
    remote_spec_t spec = fixture_default();
    fixture_remote(&capture, &spec);
    uint16_t unit = frames_unit_us(&capture);
    CHECK(unit >= 340 && unit <= 360); /* 350 us, give or take the jitter */
    CHECK_EQ(frames_gap_us(&capture), unit * FRAMES_GAP_UNITS);

    /* A few noise blips shorter than the unit must not pose as it. */
    capture.samples[2] = 90;
    capture.samples[40] = 100;
    unit = frames_unit_us(&capture);
    CHECK(unit >= 340 && unit <= 360);
}

static void unit_is_unknown_without_pulses(void)
{
    capture.count = 1;
    capture.samples[0] = 400;
    CHECK_EQ(frames_unit_us(&capture), 0);
    CHECK_EQ(frames_gap_us(&capture), 0);
}

static void walks_the_pieces(void)
{
    remote_spec_t spec = fixture_default();
    fixture_remote(&capture, &spec);
    uint32_t gap_us = frames_gap_us(&capture);

    unsigned n = 0;
    uint16_t pos = 0;
    frame_t piece;
    while (frames_next(&capture, gap_us, &pos, &piece)) {
        CHECK_EQ(piece.start % 2, 0); /* every piece starts on an ON pulse... */
        CHECK_EQ(piece.count % 2, 1); /* ...and ends on one */
        CHECK_EQ(piece.gap_before, n > 0);
        if (n == 0) {
            CHECK_EQ(piece.count, (spec.bits - spec.skip_pairs) * 2 + 1); /* cut off */
        } else if (n <= spec.whole) {
            CHECK_EQ(piece.count, fixture_frame_samples(&spec)); /* whole */
            CHECK(piece.gap_after);
        } else {
            CHECK_EQ(piece.count, spec.last_pairs * 2 + 1); /* cut off */
            CHECK(!piece.gap_after);
        }
        n++;
    }
    CHECK_EQ(n, spec.whole + 2);
}

static void no_gap_threshold_means_one_piece(void)
{
    remote_spec_t spec = fixture_default();
    fixture_remote(&capture, &spec);
    uint16_t pos = 0;
    frame_t piece;
    CHECK(frames_next(&capture, 0, &pos, &piece));
    CHECK_EQ(piece.count, capture.count);
    CHECK(!frames_next(&capture, 0, &pos, &piece));
}

static void analyze_finds_the_frame_length(void)
{
    remote_spec_t spec = fixture_default();
    fixture_remote(&capture, &spec);
    frames_info_t info;
    frames_analyze(&capture, &info);
    CHECK_EQ(info.pieces, spec.whole + 2);
    CHECK_EQ(info.frame_len, fixture_frame_samples(&spec));
    CHECK_EQ(info.frame_count, spec.whole);
    CHECK(info.first_frame.gap_before);
}

static void trims_to_whole_frames(void)
{
    remote_spec_t spec = fixture_default();
    fixture_remote(&capture, &spec);
    /* Remember what the first whole frame looks like. */
    uint16_t first_whole[64];
    unsigned first_piece = (spec.bits - spec.skip_pairs) * 2 + 1;
    memcpy(first_whole, &capture.samples[first_piece + 1], sizeof first_whole);

    CHECK_EQ(frames_trim(&capture), spec.whole);

    /* N frames and the N - 1 gaps between them. */
    unsigned frame = fixture_frame_samples(&spec);
    CHECK_EQ(capture.count, spec.whole * frame + spec.whole - 1);
    CHECK(memcmp(capture.samples, first_whole, sizeof first_whole) == 0);

    /* Trimming again changes nothing: it is already whole frames. */
    uint16_t count = capture.count;
    CHECK_EQ(frames_trim(&capture), spec.whole);
    CHECK_EQ(capture.count, count);
}

static void keeps_a_last_frame_that_is_whole(void)
{
    /* The recording ended exactly at the end of a frame (the remote's
     * button was let go): that frame is as good as the others. */
    remote_spec_t spec = fixture_default();
    spec.last_pairs = 0;
    fixture_remote(&capture, &spec);
    CHECK_EQ(frames_trim(&capture), spec.whole);
    CHECK_EQ(capture.count, spec.whole * fixture_frame_samples(&spec) + spec.whole - 1);
}

static void keeps_a_noisy_frame_between_whole_ones(void)
{
    /* A whole repeat with an extra noise pulse in it is still bounded by
     * gaps, so it stays. (The decoder will outvote it.) */
    remote_spec_t spec = fixture_default();
    spec.whole = 5;
    fixture_remote(&capture, &spec);
    unsigned first_piece = (spec.bits - spec.skip_pairs) * 2 + 1;
    unsigned frame = fixture_frame_samples(&spec);
    unsigned third = first_piece + 1 + 2 * (frame + 1);
    /* Split one long OFF in the third frame with a short ON: two samples more. */
    memmove(&capture.samples[third + 3], &capture.samples[third + 1],
            (capture.count - third - 1) * sizeof capture.samples[0]);
    capture.samples[third + 1] = 500;
    capture.samples[third + 2] = 200;
    capture.samples[third + 3] = 350;
    capture.count += 2;

    CHECK_EQ(frames_trim(&capture), spec.whole);
    CHECK_EQ(capture.count, spec.whole * frame + spec.whole - 1 + 2);
}

static void leaves_unsure_captures_alone(void)
{
    /* No gaps at all: one long piece. */
    capture.count = 0;
    for (int i = 0; i < 101; i++) {
        capture.samples[capture.count++] = (uint16_t)(i % 2 ? 1050 : 350);
    }
    CHECK_EQ(frames_trim(&capture), 0);
    CHECK_EQ(capture.count, 101);

    /* One gap: two cut-off pieces, and no repeat to prove a frame length. */
    remote_spec_t spec = fixture_default();
    spec.whole = 0;
    fixture_remote(&capture, &spec);
    uint16_t count = capture.count;
    CHECK_EQ(frames_trim(&capture), 0);
    CHECK_EQ(capture.count, count);
}

void test_frames(void)
{
    finds_the_time_unit();
    unit_is_unknown_without_pulses();
    walks_the_pieces();
    no_gap_threshold_means_one_piece();
    analyze_finds_the_frame_length();
    trims_to_whole_frames();
    keeps_a_last_frame_that_is_whole();
    keeps_a_noisy_frame_between_whole_ones();
    leaves_unsure_captures_alone();
}
