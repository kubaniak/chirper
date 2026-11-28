/*
 * spectrum.h - the bookkeeping behind the band scan.
 *
 * A scan sweeps the radio across a range of frequencies, measuring signal
 * strength (RSSI) at each step, over and over. This module plans the sweep
 * and keeps the results; the app does the measuring (cc1101_measure_rssi_dbm)
 * and the UI draws them. The screen is 128 pixels wide, so the range is cut
 * into 128 columns, each measured at one or more steps.
 *
 * Three ideas make the picture useful:
 *
 * - Peak hold. A remote is only on the air while its button is held, and its
 *   carrier switches on and off hundreds of times a second, so any single
 *   reading may miss it. Each column shows the strongest reading recently
 *   seen there, sinking slowly (SPECTRUM_DECAY_DB per sweep) once it is gone.
 *
 * - A background per column. Chirper's own electronics are the loudest
 *   thing in the room: harmonics of the Pico's 12 MHz crystal, USB, the
 *   display. They show up as spikes that never go away. Each column tracks
 *   its own quiet level, and a signal counts as "found" by how far it rises
 *   ABOVE that, not by how strong it is.
 *
 * - Columns the chip cannot tune (the CC1101 has a hole from 348 to 387 MHz)
 *   are marked and skipped.
 *
 * Pure logic, no hardware: tested by tests/test_spectrum.c.
 */
#ifndef SPECTRUM_H
#define SPECTRUM_H

#include <stdbool.h>
#include <stdint.h>

#define SPECTRUM_COLUMNS 128u

/* A column with nothing to show (not tunable, or not measured yet). */
#define SPECTRUM_NO_DATA INT8_MIN

/* How fast the peak-hold display sinks back once a signal is gone. */
#define SPECTRUM_DECAY_DB 3

/* How far above its column's background a reading must rise to count as a
 * signal. Noise alone wanders a few dB; a remote nearby stands 30+ dB out. */
#define SPECTRUM_MIN_RISE_DB 12

typedef bool (*spectrum_tunable_fn)(uint32_t freq_hz);

typedef struct {
    /* The plan */
    uint32_t start_hz;  /* left edge of column 0 */
    uint32_t column_hz; /* width of one column */
    uint8_t steps;      /* measurements per column */
    spectrum_tunable_fn tunable;

    /* The picture */
    int8_t level[SPECTRUM_COLUMNS];           /* peak-hold dBm, or SPECTRUM_NO_DATA */
    int16_t background_x16[SPECTRUM_COLUMNS]; /* quiet level, in 1/16 dB; INT16_MIN = unknown */
    bool column_tunable[SPECTRUM_COLUMNS];

    /* Where the sweep is */
    uint16_t step;         /* 0 .. SPECTRUM_COLUMNS * steps - 1 */
    int sweep_max_dbm;     /* strongest reading so far in the current column */
    uint32_t sweep_max_hz; /* ...and the frequency it was at */
    uint32_t sweeps;       /* complete sweeps so far */

    /* The strongest signal found since the start */
    bool found;
    uint8_t best_column;
    uint32_t best_hz;
    int best_dbm;
    int best_rise_db; /* how far it rose above the background */
} spectrum_t;

/*
 * Plan a sweep of span_hz starting at start_hz, with `steps` measurements
 * per column (use enough that the receive filter is wider than one step, or
 * a narrow signal between steps is missed). `initial_background_dbm` seeds
 * every column's quiet level; pass SPECTRUM_NO_DATA to learn it from the
 * first sweep instead.
 */
void spectrum_init(spectrum_t *s, uint32_t start_hz, uint32_t span_hz, unsigned steps,
                   spectrum_tunable_fn tunable, int initial_background_dbm);

/* The frequency to measure next (untunable steps are skipped). 0 if no step
 * in the whole range is tunable. Pass its RSSI to spectrum_record(). */
uint32_t spectrum_next_hz(spectrum_t *s);

/* The result of measuring at the frequency spectrum_next_hz() returned. */
void spectrum_record(spectrum_t *s, int dbm);

/* Centre frequency of a column. */
uint32_t spectrum_column_hz(const spectrum_t *s, unsigned column);

/* A column's quiet level in whole dB, or SPECTRUM_NO_DATA if not known yet. */
int spectrum_background_dbm(const spectrum_t *s, unsigned column);

#endif /* SPECTRUM_H */
