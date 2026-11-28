#include "frames.h"

#include <stdlib.h>
#include <string.h>

/* Durations within 25 % of a group's running average join that group. Same
 * rule as `cluster` in tools/analyze_capture.py. */
#define CLUSTER_TOLERANCE_PERCENT 25u

/* Working space for sorting. `static` because it is too big for the stack
 * (the Pico gives the main program 2 KB), at the price that these functions
 * must not be called from two places at once. Fine: there is one main loop. */
static uint16_t scratch[CAPTURE_MAX_SAMPLES / 2 + 1];

static int compare_u16(const void *a, const void *b)
{
    uint16_t x = *(const uint16_t *)a;
    uint16_t y = *(const uint16_t *)b;
    return (x > y) - (x < y);
}

uint16_t frames_unit_us(const capture_t *capture)
{
    /* Collect the ON pulses (even indices) and sort them. */
    unsigned marks = 0;
    for (unsigned i = 0; i < capture->count; i += 2) {
        scratch[marks++] = capture->samples[i];
    }
    if (marks < 2) {
        return 0;
    }
    qsort(scratch, marks, sizeof scratch[0], compare_u16);

    /*
     * Walk the sorted list, grouping similar durations. The first group big
     * enough to matter is the unit. "Big enough" = at least 3 pulses and 5 %
     * of them, so that one or two noise blips cannot pose as the unit.
     */
    unsigned needed = marks / 20u > 3u ? marks / 20u : 3u;
    uint32_t group_sum = 0, group_n = 0;
    uint32_t best_sum = 0, best_n = 0; /* fallback: the largest group */

    for (unsigned i = 0; i <= marks; i++) {
        bool joins = false;
        if (i < marks && group_n > 0) {
            uint32_t average = group_sum / group_n;
            joins = scratch[i] * 100u <= average * (100u + CLUSTER_TOLERANCE_PERCENT);
        }
        if (!joins && group_n > 0) {
            /* The current group has ended. */
            if (group_n >= needed) {
                return (uint16_t)((group_sum + group_n / 2u) / group_n);
            }
            if (group_n > best_n) {
                best_sum = group_sum;
                best_n = group_n;
            }
            group_sum = 0;
            group_n = 0;
        }
        if (i < marks) {
            group_sum += scratch[i];
            group_n++;
        }
    }
    return (uint16_t)((best_sum + best_n / 2u) / best_n);
}

uint32_t frames_gap_us(const capture_t *capture)
{
    return frames_unit_us(capture) * FRAMES_GAP_UNITS;
}

bool frames_next(const capture_t *capture, uint32_t gap_us, uint16_t *pos, frame_t *piece)
{
    uint16_t start = *pos;
    if (start >= capture->count) {
        return false;
    }

    /* Step through the OFF pulses (odd indices) until one is a gap. A
     * gap_us of 0 means "no gaps known": the piece runs to the end. */
    unsigned i = start + 1u;
    while (i < capture->count && !(gap_us > 0 && capture->samples[i] >= gap_us)) {
        i += 2u;
    }
    unsigned end = i < capture->count ? i : capture->count;

    piece->start = start;
    piece->count = (uint16_t)(end - start);
    /* A capture should end on an ON pulse; if this one ends on an OFF, leave
     * that OFF out so the piece still ends on an ON. */
    if (piece->count % 2u == 0u) {
        piece->count--;
    }
    piece->gap_before = start > 0;
    piece->gap_after = i < capture->count;

    *pos = (uint16_t)(i + 1u); /* the next piece starts after the gap */
    return true;
}

void frames_analyze(const capture_t *capture, frames_info_t *info)
{
    memset(info, 0, sizeof *info);
    info->unit_us = frames_unit_us(capture);
    info->gap_us = (uint32_t)info->unit_us * FRAMES_GAP_UNITS;

    /*
     * Find the most common piece length by brute force: for each piece,
     * count the pieces with the same length. That is pieces x samples steps,
     * a few thousand for a real capture. Ties go to the longer length,
     * because cut-off pieces are shorter than whole ones.
     */
    uint16_t pos = 0;
    frame_t piece;
    while (frames_next(capture, info->gap_us, &pos, &piece)) {
        info->pieces++;

        unsigned same = 0;
        uint16_t pos2 = 0;
        frame_t other;
        frame_t first_same = piece;
        bool have_first = false;
        while (frames_next(capture, info->gap_us, &pos2, &other)) {
            if (other.count == piece.count) {
                if (!have_first) {
                    first_same = other;
                    have_first = true;
                }
                same++;
            }
        }
        bool better = same > info->frame_count ||
                      (same == info->frame_count && piece.count > info->frame_len);
        if (same >= 2 && better) {
            info->frame_count = (uint16_t)same;
            info->frame_len = piece.count;
            info->first_frame = first_same;
        }
    }
}

unsigned frames_trim(capture_t *capture)
{
    frames_info_t info;
    frames_analyze(capture, &info);
    if (info.frame_count < 2) {
        return 0; /* no frame length confirmed by a repeat: do not guess */
    }

    /* Keep everything from the first whole frame to the end of the last one.
     * Pieces in between are kept even if a noise pulse changed their length:
     * they are still a complete repeat, bounded by gaps on both sides. */
    uint16_t keep_from = info.first_frame.start;
    uint16_t keep_to = keep_from; /* one past the last sample kept */

    uint16_t pos = 0;
    frame_t piece;
    while (frames_next(capture, info.gap_us, &pos, &piece)) {
        if (piece.start >= keep_from && piece.count == info.frame_len) {
            keep_to = (uint16_t)(piece.start + piece.count);
        }
    }

    unsigned kept = 0;
    pos = 0;
    while (frames_next(capture, info.gap_us, &pos, &piece)) {
        if (piece.start >= keep_from && piece.start < keep_to) {
            kept++;
        }
    }

    /* Slide the kept samples down to the start. memmove, not memcpy: the
     * source and destination overlap. keep_from is even (pieces start on an
     * ON pulse), so every sample keeps its ON/OFF meaning. */
    uint16_t count = (uint16_t)(keep_to - keep_from);
    memmove(capture->samples, capture->samples + keep_from, count * sizeof capture->samples[0]);
    capture->count = count;
    return kept;
}
