#include "fixtures.h"

#include <assert.h>

/* A tiny random number generator (a "linear congruential generator"), so the
 * jitter is the same on every run and every machine: tests must not be flaky. */
static uint32_t rng_state;

static unsigned jitter(unsigned amount)
{
    rng_state = rng_state * 1664525u + 1013904223u;
    if (amount == 0) {
        return 0;
    }
    return (rng_state >> 8) % (2u * amount + 1u); /* 0 .. 2 * amount */
}

static void put(capture_t *capture, unsigned duration_us, unsigned jitter_us)
{
    assert(capture->count < CAPTURE_MAX_SAMPLES);
    capture->samples[capture->count++] = (uint16_t)(duration_us - jitter_us + jitter(jitter_us));
}

remote_spec_t fixture_default(void)
{
    remote_spec_t spec = {
        .code = 0xA5C33Cu,
        .bits = 24,
        .unit_us = 350,
        .whole = 9,
        .skip_pairs = 17,
        .last_pairs = 4,
        .jitter_us = 30,
        .seed = 1,
    };
    return spec;
}

unsigned fixture_frame_samples(const remote_spec_t *spec)
{
    return spec->bits * 2u + 1u;
}

/* Bit pairs from `first` to `last_exclusive`, then (optionally) tail + gap. */
static void put_frame(capture_t *capture, const remote_spec_t *spec, unsigned first,
                      unsigned last_exclusive, int with_tail)
{
    unsigned t = spec->unit_us;
    for (unsigned b = first; b < last_exclusive; b++) {
        int one = (int)((spec->code >> (spec->bits - 1u - b)) & 1u);
        put(capture, one ? 3u * t : t, spec->jitter_us);
        put(capture, one ? t : 3u * t, spec->jitter_us);
    }
    if (with_tail) {
        put(capture, t, spec->jitter_us);
        put(capture, 31u * t, spec->jitter_us * 4u);
    }
}

void fixture_remote(capture_t *capture, const remote_spec_t *spec)
{
    rng_state = spec->seed;
    capture->freq_hz = 433920000u;
    capture->count = 0;

    /* The cut-off first frame: its last bits, tail and gap. */
    put_frame(capture, spec, spec->skip_pairs, spec->bits, 1);
    for (unsigned f = 0; f < spec->whole; f++) {
        put_frame(capture, spec, 0, spec->bits, 1);
    }
    if (spec->last_pairs > 0) {
        /* The cut-off last frame: its first few bits, and the ON pulse of the
         * next, so the capture ends on ON as capture_finish() leaves it. */
        put_frame(capture, spec, 0, spec->last_pairs, 0);
        int one = (int)((spec->code >> (spec->bits - 1u - spec->last_pairs)) & 1u);
        put(capture, one ? 3u * spec->unit_us : spec->unit_us, spec->jitter_us);
    } else {
        capture->count--; /* end on the last tail, without its gap */
    }
}
