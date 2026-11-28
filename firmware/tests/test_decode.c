#include <string.h>

#include "decode.h"
#include "fixtures.h"
#include "frames.h"
#include "test.h"

static capture_t capture;
static capture_t clean;
static decoded_t decoded;

static int near(unsigned value, unsigned expected, unsigned tolerance)
{
    return value + tolerance >= expected && value <= expected + tolerance;
}

static void decodes_a_typical_remote(void)
{
    remote_spec_t spec = fixture_default();
    fixture_remote(&capture, &spec);

    CHECK(decode_pwm(&capture, &decoded));
    CHECK_EQ(decoded.bits, 24);
    CHECK_EQ(decoded.code, 0xA5C33Cu);
    CHECK_EQ(decoded.frames, spec.whole); /* the cut-off ends lose the vote */
    CHECK_EQ(decoded.pieces, spec.whole + 2);

    /* Averages of jittered timings land close to the true values. */
    CHECK(near(decoded.mark_us[0], 350, 15));
    CHECK(near(decoded.space_us[0], 1050, 15));
    CHECK(near(decoded.mark_us[1], 1050, 15));
    CHECK(near(decoded.space_us[1], 350, 15));
    CHECK(near(decoded.tail_us, 350, 15));
    CHECK(near(decoded.gap_us, 31 * 350, 60));
}

static void decodes_an_untrimmed_or_trimmed_capture_the_same(void)
{
    remote_spec_t spec = fixture_default();
    fixture_remote(&capture, &spec);
    decoded_t before;
    CHECK(decode_pwm(&capture, &before));
    frames_trim(&capture);
    CHECK(decode_pwm(&capture, &decoded));
    CHECK_EQ(decoded.code, before.code);
    CHECK_EQ(decoded.frames, before.frames);
}

static void outvotes_a_damaged_frame(void)
{
    remote_spec_t spec = fixture_default();
    fixture_remote(&capture, &spec);
    /* Swap the halves of one bit in the second whole frame: it now reads
     * differently, and must lose the vote rather than spoil the result. */
    unsigned first_piece = (spec.bits - spec.skip_pairs) * 2 + 1;
    unsigned frame = fixture_frame_samples(&spec);
    unsigned bit = first_piece + 1 + (frame + 1) + 6;
    uint16_t mark = capture.samples[bit];
    capture.samples[bit] = capture.samples[bit + 1];
    capture.samples[bit + 1] = mark;

    CHECK(decode_pwm(&capture, &decoded));
    CHECK_EQ(decoded.code, 0xA5C33Cu);
    CHECK_EQ(decoded.frames, spec.whole - 1);
}

static void a_stretched_pulse_costs_only_its_frame(void)
{
    remote_spec_t spec = fixture_default();
    fixture_remote(&capture, &spec);
    /* Same bit value, but one ON pulse twice as long as it should be. */
    unsigned first_piece = (spec.bits - spec.skip_pairs) * 2 + 1;
    unsigned zero_bit = first_piece + 1 + 2; /* bit 1 of 0xA5C33C is a 0 */
    capture.samples[zero_bit] = 600;         /* still shorter than its OFF: still a 0 */

    CHECK(decode_pwm(&capture, &decoded));
    CHECK_EQ(decoded.code, 0xA5C33Cu);
    CHECK_EQ(decoded.frames, spec.whole - 1);
    CHECK(near(decoded.mark_us[0], 350, 15)); /* not dragged towards 600 */
}

static void refuses_what_is_not_pulse_width_code(void)
{
    /* Manchester-like: pulses of 1 T and 2 T, many pairs with equal halves. */
    capture.count = 0;
    for (int frame = 0; frame < 6; frame++) {
        for (int i = 0; i < 20; i++) {
            capture.samples[capture.count++] = 400;
            capture.samples[capture.count++] = (uint16_t)(i % 3 == 0 ? 800 : 400);
        }
        capture.samples[capture.count++] = 400;
        capture.samples[capture.count++] = 12000;
    }
    capture.count--; /* end on an ON pulse */
    CHECK(!decode_pwm(&capture, &decoded));
    CHECK_EQ(decoded.bits, 0);
}

static void needs_two_frames_that_agree(void)
{
    remote_spec_t spec = fixture_default();
    spec.whole = 1;
    fixture_remote(&capture, &spec);
    CHECK(!decode_pwm(&capture, &decoded));

    spec.whole = 2;
    fixture_remote(&capture, &spec);
    CHECK(decode_pwm(&capture, &decoded));
}

static void handles_codes_of_all_zeros_or_ones(void)
{
    /* Only one kind of bit: the other kind's timings are simply unknown,
     * and never needed. */
    remote_spec_t spec = fixture_default();
    spec.code = 0;
    fixture_remote(&capture, &spec);
    CHECK(decode_pwm(&capture, &decoded));
    CHECK_EQ(decoded.code, 0);
    CHECK_EQ(decoded.mark_us[1], 0);

    spec.code = 0xFFFFFFu;
    fixture_remote(&capture, &spec);
    CHECK(decode_pwm(&capture, &decoded));
    CHECK_EQ(decoded.code, 0xFFFFFFu);
}

static void synthesizes_clean_timings(void)
{
    remote_spec_t spec = fixture_default();
    fixture_remote(&capture, &spec);
    CHECK(decode_pwm(&capture, &decoded));

    CHECK_EQ(decode_synthesize(&decoded, 5, 433920000u, &clean), 5);
    CHECK_EQ(clean.freq_hz, 433920000u);
    CHECK_EQ(clean.count, 5 * (2 * 24 + 2) - 1);

    /* Every pulse of a kind is now exactly the same length. */
    CHECK_EQ(clean.samples[0], decoded.mark_us[1]); /* 0xA5... starts with a 1 */
    CHECK_EQ(clean.samples[1], decoded.space_us[1]);
    CHECK_EQ(clean.samples[2], decoded.mark_us[0]);
    CHECK_EQ(clean.samples[48], decoded.tail_us);
    CHECK_EQ(clean.samples[49], decoded.gap_us);
    CHECK_EQ(clean.samples[50], clean.samples[0]); /* the next frame begins */
    CHECK_EQ(clean.count % 2, 1);                  /* ends on an ON pulse */
}

static void synthesis_never_changes_the_code(void)
{
    /* The guardrail, as a test: decoding the re-synthesized capture gives
     * back exactly the bits that were heard. Try a few codes and lengths. */
    const uint64_t codes[] = {0xA5C33Cu, 0x1u, 0xFFFu, 0x123456789ABCDEFull, 0xD4DF18u};
    const unsigned bits[] = {24, 12, 12, 64, 24};
    for (unsigned i = 0; i < sizeof codes / sizeof codes[0]; i++) {
        remote_spec_t spec = fixture_default();
        spec.code = codes[i];
        spec.bits = bits[i];
        spec.whole = bits[i] == 64 ? 2 : 4;
        spec.skip_pairs = bits[i] - 2;
        spec.last_pairs = 2;
        fixture_remote(&capture, &spec);

        CHECK(decode_pwm(&capture, &decoded));
        CHECK_EQ(decoded.code, codes[i]);
        CHECK(decode_synthesize(&decoded, 3, capture.freq_hz, &clean) >= 2);

        decoded_t again;
        CHECK(decode_pwm(&clean, &again));
        CHECK_EQ(again.code, decoded.code);
        CHECK_EQ(again.bits, decoded.bits);
    }
}

static void synthesis_fits_in_a_capture(void)
{
    decoded_t big = {
        .bits = 64,
        .code = 0x5555555555555555ull,
        .mark_us = {300, 900},
        .space_us = {900, 300},
        .tail_us = 300,
        .gap_us = 9000,
    };
    /* 64 bits is 129 samples a frame: only 3 fit in 512 with their gaps. */
    CHECK_EQ(decode_synthesize(&big, 100, 433920000u, &clean), 3);
    CHECK(clean.count <= CAPTURE_MAX_SAMPLES);
    CHECK_EQ(clean.count, 3 * 130 - 1);

    decoded_t none = {0};
    CHECK_EQ(decode_synthesize(&none, 5, 433920000u, &clean), 0);
    CHECK_EQ(clean.count, 0);
}

void test_decode(void)
{
    decodes_a_typical_remote();
    decodes_an_untrimmed_or_trimmed_capture_the_same();
    outvotes_a_damaged_frame();
    a_stretched_pulse_costs_only_its_frame();
    refuses_what_is_not_pulse_width_code();
    needs_two_frames_that_agree();
    handles_codes_of_all_zeros_or_ones();
    synthesizes_clean_timings();
    synthesis_never_changes_the_code();
    synthesis_fits_in_a_capture();
}
