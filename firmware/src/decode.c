#include "decode.h"

#include <string.h>

#include "frames.h"

/* In a pulse-width bit, the long half is about 3 times the short half (some
 * remotes use 2). Below 1.5 times, the halves are "about equal" and this is
 * not pulse-width encoding at all (Manchester code looks like that). */
#define PAIR_RATIO_PERCENT 150u

/* A frame's pulses must each be within this much of the average for their
 * kind to count towards the clean timings. A real remote is far more
 * consistent than that; a frame that is not has been hit by noise. */
#define TIMING_TOLERANCE_PERCENT 35u

static bool within(uint32_t value, uint32_t reference, uint32_t percent)
{
    uint32_t difference = value > reference ? value - reference : reference - value;
    return difference * 100u <= reference * percent;
}

/* Decode one piece into bits. False if it is not pulse-width encoded. */
static bool decode_piece(const capture_t *capture, const frame_t *piece, uint8_t *bits,
                         uint64_t *code)
{
    unsigned pairs = (piece->count - 1u) / 2u; /* the last ON pulse is the tail */
    if (pairs == 0 || pairs > DECODE_MAX_BITS) {
        return false;
    }

    uint64_t value = 0;
    for (unsigned b = 0; b < pairs; b++) {
        uint32_t mark = capture->samples[piece->start + 2u * b];
        uint32_t space = capture->samples[piece->start + 2u * b + 1u];
        uint32_t shorter = mark < space ? mark : space;
        uint32_t longer = mark < space ? space : mark;
        if (longer * 100u < shorter * PAIR_RATIO_PERCENT) {
            return false;
        }
        value = (value << 1) | (mark > space ? 1u : 0u); /* the longer half says the bit */
    }
    *bits = (uint8_t)pairs;
    *code = value;
    return true;
}

static uint16_t tail_of(const capture_t *capture, const frame_t *piece)
{
    return capture->samples[piece->start + piece->count - 1u];
}

/* Same bits, and an end pulse of about the same length? */
static bool same_frame(const capture_t *capture, const frame_t *a, uint8_t a_bits, uint64_t a_code,
                       const frame_t *b)
{
    uint8_t b_bits;
    uint64_t b_code;
    return decode_piece(capture, b, &b_bits, &b_code) && b_bits == a_bits && b_code == a_code &&
           within(tail_of(capture, b), tail_of(capture, a), TIMING_TOLERANCE_PERCENT);
}

/* Sums for working out the average length of each kind of pulse. */
typedef struct {
    uint32_t mark_sum[2], mark_n[2];
    uint32_t space_sum[2], space_n[2];
    uint32_t tail_sum, tail_n;
    uint32_t gap_sum, gap_n;
} timing_sums_t;

static uint16_t average(uint32_t sum, uint32_t n)
{
    return n > 0 ? (uint16_t)((sum + n / 2u) / n) : 0u;
}

static void add_timings(const capture_t *capture, const frame_t *piece, uint64_t code, uint8_t bits,
                        timing_sums_t *sums)
{
    for (unsigned b = 0; b < bits; b++) {
        unsigned bit = (unsigned)((code >> (bits - 1u - b)) & 1u);
        sums->mark_sum[bit] += capture->samples[piece->start + 2u * b];
        sums->mark_n[bit]++;
        sums->space_sum[bit] += capture->samples[piece->start + 2u * b + 1u];
        sums->space_n[bit]++;
    }
    sums->tail_sum += tail_of(capture, piece);
    sums->tail_n++;
    if (piece->gap_after) {
        sums->gap_sum += capture->samples[piece->start + piece->count];
        sums->gap_n++;
    }
}

/* Is every pulse of this piece close to the average for its kind? */
static bool timings_consistent(const capture_t *capture, const frame_t *piece, const decoded_t *d)
{
    for (unsigned b = 0; b < d->bits; b++) {
        unsigned bit = (unsigned)((d->code >> (d->bits - 1u - b)) & 1u);
        if (!within(capture->samples[piece->start + 2u * b], d->mark_us[bit],
                    TIMING_TOLERANCE_PERCENT) ||
            !within(capture->samples[piece->start + 2u * b + 1u], d->space_us[bit],
                    TIMING_TOLERANCE_PERCENT)) {
            return false;
        }
    }
    return true;
}

bool decode_pwm(const capture_t *capture, decoded_t *out)
{
    memset(out, 0, sizeof *out);
    uint32_t gap_us = frames_gap_us(capture);
    if (gap_us == 0) {
        return false;
    }

    /*
     * The vote. For each piece that decodes, count how many pieces carry the
     * same frame, and keep the winner. Brute force again: pieces x pieces,
     * which for ten frames is a hundred little comparisons.
     */
    frame_t winner = {0};
    uint8_t winner_bits = 0;
    uint64_t winner_code = 0;
    unsigned winner_votes = 0;

    uint16_t pos = 0;
    frame_t piece;
    while (frames_next(capture, gap_us, &pos, &piece)) {
        out->pieces++;
        uint8_t bits;
        uint64_t code;
        if (!decode_piece(capture, &piece, &bits, &code)) {
            continue;
        }
        unsigned votes = 0;
        uint16_t pos2 = 0;
        frame_t other;
        while (frames_next(capture, gap_us, &pos2, &other)) {
            if (same_frame(capture, &piece, bits, code, &other)) {
                votes++;
            }
        }
        if (votes > winner_votes) {
            winner = piece;
            winner_bits = bits;
            winner_code = code;
            winner_votes = votes;
        }
    }
    if (winner_votes < DECODE_MIN_FRAMES) {
        return false;
    }

    out->bits = winner_bits;
    out->code = winner_code;

    /*
     * Average each kind of pulse, in two rounds. Round 1 averages over every
     * frame that voted for the winner. Round 2 averages again over only the
     * frames whose every pulse is close to the round-1 averages, so that one
     * frame with a stretched pulse (noise, a dropout) cannot drag the clean
     * timings off. Frames that fail round 2 lose their vote.
     */
    unsigned voters = 0;
    for (int round = 1; round <= 2; round++) {
        timing_sums_t sums;
        memset(&sums, 0, sizeof sums);
        voters = 0;
        pos = 0;
        while (frames_next(capture, gap_us, &pos, &piece)) {
            if (!same_frame(capture, &winner, winner_bits, winner_code, &piece)) {
                continue;
            }
            if (round == 2 && !timings_consistent(capture, &piece, out)) {
                continue;
            }
            add_timings(capture, &piece, winner_code, winner_bits, &sums);
            voters++;
        }
        if (voters < DECODE_MIN_FRAMES) {
            memset(out, 0, sizeof *out);
            return false;
        }
        if (sums.gap_n == 0) {
            /* Every agreeing frame happened to be last. Use any gap at all:
             * there is at least one, or there would be only one piece. */
            pos = 0;
            while (frames_next(capture, gap_us, &pos, &piece)) {
                if (piece.gap_after) {
                    sums.gap_sum += capture->samples[piece.start + piece.count];
                    sums.gap_n++;
                }
            }
        }
        for (unsigned bit = 0; bit < 2u; bit++) {
            out->mark_us[bit] = average(sums.mark_sum[bit], sums.mark_n[bit]);
            out->space_us[bit] = average(sums.space_sum[bit], sums.space_n[bit]);
        }
        out->tail_us = average(sums.tail_sum, sums.tail_n);
        out->gap_us = average(sums.gap_sum, sums.gap_n);
    }
    out->frames = (uint16_t)voters;
    return true;
}

static void append(capture_t *out, uint16_t duration_us)
{
    out->samples[out->count++] = duration_us;
}

unsigned decode_synthesize(const decoded_t *decoded, unsigned repeats, uint32_t freq_hz,
                           capture_t *out)
{
    out->freq_hz = freq_hz;
    out->count = 0;
    if (decoded->bits == 0 || decoded->bits > DECODE_MAX_BITS) {
        return 0;
    }

    /* Each frame is 2 samples per bit plus the tail, and each frame but the
     * last is followed by a gap: n frames take n * (frame + 1) - 1 samples. */
    unsigned frame_samples = 2u * decoded->bits + 1u;
    unsigned fit = (CAPTURE_MAX_SAMPLES + 1u) / (frame_samples + 1u);
    if (repeats > fit) {
        repeats = fit;
    }

    for (unsigned r = 0; r < repeats; r++) {
        for (unsigned b = 0; b < decoded->bits; b++) {
            unsigned bit = (unsigned)((decoded->code >> (decoded->bits - 1u - b)) & 1u);
            append(out, decoded->mark_us[bit]);
            append(out, decoded->space_us[bit]);
        }
        append(out, decoded->tail_us);
        if (r + 1u < repeats) {
            append(out, decoded->gap_us);
        }
    }
    return repeats;
}
