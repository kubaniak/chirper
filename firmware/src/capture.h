/*
 * capture.h - what a recorded signal looks like in memory, and the logic
 * that builds one from a stream of raw pulses.
 *
 * A capture is nothing more than a list of durations in microseconds that
 * alternate carrier ON, carrier OFF, ON, OFF... always starting with ON:
 *
 *     samples[] = { 350, 1050,  350, 1050,  1050, 350, ... }
 *                   ON   OFF    ON   OFF    ON    OFF
 *
 *         ___        ___        _________
 *     ___|   |______|   |______|         |___ ...
 *
 * Because the levels strictly alternate, the level never needs storing: an
 * even index is ON (a "mark"), an odd index is OFF (a "space").
 *
 * We do not try to understand the signal (which bits, which protocol). We
 * record its shape and replay the shape. That only works for remotes that
 * send the same thing every time - see docs/03 on why rolling codes are out
 * of scope.
 *
 * Pure logic, no hardware: tested on the PC by tests/test_capture.c.
 */
#ifndef CAPTURE_H
#define CAPTURE_H

#include <stdbool.h>
#include <stdint.h>

/* Typical remotes send a 50-pulse frame and repeat it while the button is
 * held; a receiver wants to see a few repeats. 512 samples holds about ten. */
#define CAPTURE_MAX_SAMPLES 512

/* A duration is stored in 16 bits, so longer gaps are clipped to 65.5 ms.
 * Halving the size of every sample is worth it: nothing a receiver cares
 * about lasts that long. */
#define CAPTURE_MAX_DURATION_US 65535u

typedef struct {
    uint32_t freq_hz;                      /* carrier frequency it was recorded on */
    uint16_t count;                        /* how many entries of samples[] are valid */
    uint16_t samples[CAPTURE_MAX_SAMPLES]; /* microseconds; even = ON, odd = OFF */
} capture_t;

/* Sum of all durations: how long the capture takes to play. */
uint32_t capture_total_us(const capture_t *capture);

/* ---- Building a capture from raw pulses ----------------------------------- */

typedef struct {
    capture_t *capture;
    uint16_t min_pulse_us;
} capture_builder_t;

/* Start a new, empty capture in *capture. */
void capture_begin(capture_builder_t *builder, capture_t *capture, uint32_t freq_hz,
                   uint16_t min_pulse_us);

/*
 * Add the next pulse: `level` held for `duration_us`. Cleans up as it goes:
 *   - anything before the first ON pulse is skipped;
 *   - pulses shorter than min_pulse_us are glitches and are absorbed into
 *     their surroundings (see capture.c).
 * Returns false once the capture is full and the pulse was not stored.
 */
bool capture_add(capture_builder_t *builder, bool level, uint32_t duration_us);

/*
 * Finish: keep at most `keep_count` samples (the caller knows roughly where
 * the real signal ended and noise began), then drop a trailing OFF so the
 * capture ends on an ON pulse. Playback always switches the carrier off at
 * the end, so a final OFF duration would carry no information.
 */
void capture_finish(capture_builder_t *builder, uint16_t keep_count);

#endif /* CAPTURE_H */
