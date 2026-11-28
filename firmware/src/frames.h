/*
 * frames.h - find the repeated frames inside a capture.
 *
 * A remote repeats its message for as long as you hold the button, with a
 * long silence (the "gap") after each copy. A capture is therefore:
 *
 *     ..end of a frame | gap | frame | gap | frame | gap | ... | start of a fr..
 *       (we started                                              (we stopped
 *        mid-frame)                                               mid-frame)
 *
 * Cut it at the gaps and you get "pieces". The ones in the middle are whole
 * frames; the first and last are usually cut off. This module finds the
 * pieces, works out which length is the real frame length, and can trim a
 * capture down to whole frames only (roadmap: "trim captures to whole
 * frames"). It is the C version of what tools/analyze_capture.py does with
 * `estimate_unit` and `split_frames`, using the same rules.
 *
 * Pure logic, no hardware: tested by tests/test_frames.c.
 */
#ifndef FRAMES_H
#define FRAMES_H

#include <stdbool.h>
#include <stdint.h>

#include "capture.h"

/* An OFF pulse at least this many time units (T) long separates two frames.
 * Inside a frame, the longest OFF is typically 3 T; between frames, 10..40 T. */
#define FRAMES_GAP_UNITS 8u

/*
 * The capture's basic time unit T, in microseconds: the typical length of its
 * shortest *common* ON pulse. Remotes build everything out of multiples of
 * one unit. Returns 0 if there are too few pulses to tell.
 */
uint16_t frames_unit_us(const capture_t *capture);

/* The shortest OFF pulse that counts as a frame gap: FRAMES_GAP_UNITS * T.
 * 0 if the unit is unknown, meaning "no gaps": the capture is one piece. */
uint32_t frames_gap_us(const capture_t *capture);

/* One piece of a capture, between two gaps (or a gap and an end). */
typedef struct {
    uint16_t start;  /* index of its first sample, always an ON pulse */
    uint16_t count;  /* number of samples; odd, so it also ends on an ON pulse */
    bool gap_before; /* false for the very first piece */
    bool gap_after;  /* false for the very last piece */
} frame_t;

/*
 * Walk through the pieces in order. Set *pos = 0 first, then call until it
 * returns false:
 *
 *     uint16_t pos = 0;
 *     frame_t piece;
 *     while (frames_next(capture, gap_us, &pos, &piece)) { ... }
 */
bool frames_next(const capture_t *capture, uint32_t gap_us, uint16_t *pos, frame_t *piece);

typedef struct {
    uint16_t unit_us;     /* T */
    uint32_t gap_us;      /* the gap threshold used */
    uint16_t pieces;      /* how many pieces the gaps cut the capture into */
    uint16_t frame_len;   /* the most common piece length, in samples: a whole frame */
    uint16_t frame_count; /* how many pieces have that length */
    frame_t first_frame;  /* the first of them */
} frames_info_t;

/*
 * Describe a capture's frame structure. A length counts as "the frame
 * length" only if at least two pieces share it; frame_count is 0 if none do
 * (no gaps, or every piece a different length).
 */
void frames_analyze(const capture_t *capture, frames_info_t *info);

/*
 * Trim a capture to whole frames: drop the cut-off piece before the first
 * whole frame and after the last one, keeping the gaps in between. The
 * result still starts and ends on an ON pulse. Returns how many pieces were
 * kept, or 0 if the capture was left untouched because no frame length could
 * be confirmed.
 */
unsigned frames_trim(capture_t *capture);

#endif /* FRAMES_H */
