/*
 * fixtures.h - realistic test captures, made to order.
 *
 * Builds what Chirper records from a common fixed-code remote: frames of
 * pulse-width bits, each ending in a short "tail" pulse and a long gap,
 * repeated, with the first frame cut off (recording started late) and the
 * last one cut off too (recording stopped mid-frame). Every duration gets a
 * little random jitter, the way real measurements do.
 */
#ifndef FIXTURES_H
#define FIXTURES_H

#include <stdint.h>

#include "capture.h"

typedef struct {
    uint64_t code;
    unsigned bits;
    unsigned unit_us;    /* T: short pulses are 1 T, long ones 3 T, the gap 31 T */
    unsigned whole;      /* whole frames in the middle */
    unsigned skip_pairs; /* bit pairs missing from the first, cut-off frame */
    unsigned last_pairs; /* bit pairs of the cut-off frame at the end (0 = none) */
    unsigned jitter_us;  /* each duration is off by up to this much, either way */
    uint32_t seed;       /* for the jitter */
} remote_spec_t;

/* A typical 24-bit remote: code 0xA5C33C, T = 350 us, 9 whole frames, cut
 * off at both ends, 30 us of jitter. Tests start from this and change one
 * thing. */
remote_spec_t fixture_default(void);

void fixture_remote(capture_t *capture, const remote_spec_t *spec);

/* Number of samples one whole frame takes (bits * 2 + tail). */
unsigned fixture_frame_samples(const remote_spec_t *spec);

#endif /* FIXTURES_H */
