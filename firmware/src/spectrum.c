#include "spectrum.h"

#include <string.h>

/* The background follows a quieter reading at once, and a louder one only
 * slowly: 1/32 of the difference per sweep. So a spike that is always there
 * becomes part of the background within a few seconds, while a remote that
 * is on for a second barely moves it. */
#define BACKGROUND_RISE_SHIFT 5

static uint32_t step_hz(const spectrum_t *s, unsigned step)
{
    uint32_t sub_step_hz = s->column_hz / s->steps;
    /* The middle of each sub-step, so the steps sit evenly across the column. */
    return s->start_hz + step * sub_step_hz + sub_step_hz / 2u;
}

static unsigned total_steps(const spectrum_t *s)
{
    return SPECTRUM_COLUMNS * s->steps;
}

void spectrum_init(spectrum_t *s, uint32_t start_hz, uint32_t span_hz, unsigned steps,
                   spectrum_tunable_fn tunable, int initial_background_dbm)
{
    memset(s, 0, sizeof *s);
    s->start_hz = start_hz;
    s->column_hz = span_hz / SPECTRUM_COLUMNS;
    s->steps = (uint8_t)(steps > 0 ? steps : 1);
    s->tunable = tunable;
    s->sweep_max_dbm = SPECTRUM_NO_DATA;

    for (unsigned col = 0; col < SPECTRUM_COLUMNS; col++) {
        s->level[col] = SPECTRUM_NO_DATA;
        s->background_x16[col] = initial_background_dbm == SPECTRUM_NO_DATA
                                     ? INT16_MIN
                                     : (int16_t)(initial_background_dbm * 16);
        /* A column is worth drawing if any of its steps can be tuned. */
        for (unsigned i = 0; i < s->steps; i++) {
            if (tunable(step_hz(s, col * s->steps + i))) {
                s->column_tunable[col] = true;
            }
        }
    }
}

uint32_t spectrum_column_hz(const spectrum_t *s, unsigned column)
{
    return s->start_hz + column * s->column_hz + s->column_hz / 2u;
}

int spectrum_background_dbm(const spectrum_t *s, unsigned column)
{
    int16_t x16 = s->background_x16[column];
    return x16 == INT16_MIN ? SPECTRUM_NO_DATA : x16 / 16;
}

/* Move on one step, finishing the current column if that was its last step. */
static void advance(spectrum_t *s);

uint32_t spectrum_next_hz(spectrum_t *s)
{
    /* Skip untunable steps, but give up after one full lap: if nothing is
     * tunable, there is nothing to measure. */
    for (unsigned tries = 0; tries < total_steps(s); tries++) {
        uint32_t hz = step_hz(s, s->step);
        if (s->tunable(hz)) {
            return hz;
        }
        advance(s);
    }
    return 0;
}

void spectrum_record(spectrum_t *s, int dbm)
{
    if (dbm > s->sweep_max_dbm) {
        s->sweep_max_dbm = dbm;
        s->sweep_max_hz = step_hz(s, s->step);
    }
    advance(s);
}

static int8_t clamp_dbm(int dbm)
{
    if (dbm < -127) {
        return -127; /* -128 is SPECTRUM_NO_DATA */
    }
    if (dbm > 0) {
        return 0;
    }
    return (int8_t)dbm;
}

/* A column's measurements for this sweep are complete: update its picture. */
static void finish_column(spectrum_t *s, unsigned col)
{
    int reading = s->sweep_max_dbm;
    if (reading == SPECTRUM_NO_DATA) {
        return; /* nothing was measured here (untunable) */
    }

    /* Peak hold: show the higher of this reading and the old peak, which
     * sinks a little every sweep. */
    int held = s->level[col] == SPECTRUM_NO_DATA ? reading : s->level[col] - SPECTRUM_DECAY_DB;
    s->level[col] = clamp_dbm(reading > held ? reading : held);

    /* How far above the background is this? Judge against the background as
     * it was before this reading, then let the reading update it. */
    int32_t reading_x16 = reading * 16;
    int16_t *background = &s->background_x16[col];
    if (*background == INT16_MIN) {
        *background = (int16_t)reading_x16; /* first sweep: this is what quiet looks like */
        return;
    }
    int rise_db = (int)((reading_x16 - *background) / 16);
    if (reading_x16 < *background) {
        *background = (int16_t)reading_x16;
    } else {
        *background =
            (int16_t)(*background + ((reading_x16 - *background) >> BACKGROUND_RISE_SHIFT));
    }

    if (rise_db >= SPECTRUM_MIN_RISE_DB && (!s->found || rise_db > s->best_rise_db)) {
        s->found = true;
        s->best_column = (uint8_t)col;
        s->best_hz = s->sweep_max_hz;
        s->best_dbm = reading;
        s->best_rise_db = rise_db;
    }
}

static void advance(spectrum_t *s)
{
    unsigned col = s->step / s->steps;
    bool last_step_of_column = (s->step % s->steps) == s->steps - 1u;
    if (last_step_of_column) {
        finish_column(s, col);
        s->sweep_max_dbm = SPECTRUM_NO_DATA;
    }
    s->step++;
    if (s->step >= total_steps(s)) {
        s->step = 0;
        s->sweeps++;
    }
}
