/*
 * decode.h - read the bits out of a capture, and rebuild it with clean timing.
 *
 * Most cheap fixed-code remotes use pulse-width encoding. Each bit is one ON
 * pulse followed by one OFF pulse, and which half is longer says the bit:
 *
 *      ___                       _________
 *     |   |_________            |         |___
 *       0: short ON, long OFF     1: long ON, short OFF
 *
 * Cut at the gaps (see frames.h), a frame is N such pairs plus one lone ON
 * pulse at the end, after which comes the gap:
 *
 *     [ON OFF] [ON OFF] ... [ON OFF]  ON  ......gap......
 *      bit 1    bit 2        bit N   tail
 *
 * Decoding a capture means decoding each frame, then taking the code most
 * frames agree on: the cut-off first and last frames, and any frame hit by
 * noise, simply lose the vote.
 *
 * "Re-synthesizing" means building a fresh capture from that code, using
 * the *average* measured length of each kind of pulse. Every short ON pulse
 * becomes exactly the same length, and so on, so the jitter of the recording
 * (from the remote, the radio and the measurement) is gone.
 *
 * Guardrail: decode_synthesize() only ever receives bits that decode_pwm()
 * read out of a real capture. There is no way to type in, edit or generate a
 * code. Re-synthesis changes *when* each edge happens by a few microseconds,
 * never *what* is sent. See docs/03-legal-and-ethics.md.
 *
 * This is the C version of `decode_pwm` in tools/analyze_capture.py.
 * Pure logic, no hardware: tested by tests/test_decode.c.
 */
#ifndef DECODE_H
#define DECODE_H

#include <stdbool.h>
#include <stdint.h>

#include "capture.h"

/* Longest frame we decode. Common remotes send 12, 24, 32 or 40 bits. */
#define DECODE_MAX_BITS 64u

/* A code counts only if at least this many frames carry it. One frame on
 * its own could be noise that happens to look like a code. */
#define DECODE_MIN_FRAMES 2u

typedef struct {
    uint8_t bits;         /* bits per frame */
    uint64_t code;        /* the bits; the first one received is the most significant */
    uint16_t frames;      /* frames in the capture that carry exactly this code */
    uint16_t pieces;      /* pieces in the capture altogether (see frames.h) */
    uint16_t mark_us[2];  /* average ON length of a 0 bit [0] and of a 1 bit [1] */
    uint16_t space_us[2]; /* average OFF length of a 0 bit and of a 1 bit */
    uint16_t tail_us;     /* average length of the lone ON pulse ending each frame */
    uint16_t gap_us;      /* average silence between frames */
} decoded_t;

/*
 * Try to decode a capture. Returns false - the capture is not simple
 * pulse-width encoding, or too few frames agree - and the caller should
 * simply replay it as recorded.
 */
bool decode_pwm(const capture_t *capture, decoded_t *out);

/*
 * Build a capture from a decode: `repeats` copies of the frame with a gap
 * between each, every pulse at its average length. Uses fewer repeats if
 * they would not fit in a capture_t. Returns the number of frames written.
 */
unsigned decode_synthesize(const decoded_t *decoded, unsigned repeats, uint32_t freq_hz,
                           capture_t *out);

#endif /* DECODE_H */
