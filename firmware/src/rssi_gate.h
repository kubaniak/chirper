/*
 * rssi_gate.h - throw out "ON" pulses that had no real signal behind them.
 *
 * The problem (limitation 1 in docs/06): in the 10 ms silence between two
 * frames, the receiver turns its gain up looking for something to hear, and
 * now and then the data pin flicks high on pure noise. Those blips get
 * recorded and replayed as if the remote had sent them.
 *
 * The fix: while recording, the main loop reads the signal strength (RSSI)
 * thousands of times a second anyway. Keep the last few hundred readings
 * with a timestamp. Then, for each ON pulse, look at the readings taken
 * while it lasted:
 *
 *     real pulse:   RSSI ____|''''''''''|____     some reading is strong
 *     noise blip:   RSSI ________________ ___     every reading is weak
 *     pin:              ____|''''''''''|____
 *
 * If every reading during the pulse was weak, it was noise, and the caller
 * records it as part of the surrounding OFF time instead.
 *
 * Two details:
 *  - The RSSI lags the carrier slightly, so readings from the first
 *    `lag_us` of a pulse are not used: they may still show the silence
 *    before it.
 *  - A pulse can only be judged once readings have been taken up to its
 *    end (rssi_gate_covers). And a pulse with no readings at all is never
 *    thrown out: no evidence, no verdict.
 *
 * Pure logic, no hardware: tested by tests/test_rssi_gate.c.
 */
#ifndef RSSI_GATE_H
#define RSSI_GATE_H

#include <stdbool.h>
#include <stdint.h>

/* Readings kept. At one every ~60 us this covers about 15 ms: far longer
 * than any ON pulse a remote sends. Must be a power of two. */
#define RSSI_GATE_HISTORY 256u

typedef enum {
    GATE_CARRIER, /* at least one strong reading: a real pulse */
    GATE_NOISE,   /* readings were taken, and all were weak */
    GATE_UNKNOWN, /* no readings to judge by: keep the pulse */
} gate_verdict_t;

typedef struct {
    uint32_t time_us[RSSI_GATE_HISTORY];
    int16_t dbm[RSSI_GATE_HISTORY];
    uint16_t next;  /* where the next reading goes */
    uint16_t count; /* readings stored, up to RSSI_GATE_HISTORY */
    int threshold_dbm;
    uint32_t lag_us;
} rssi_gate_t;

/* Start empty. A reading at or above threshold_dbm counts as "carrier on". */
void rssi_gate_init(rssi_gate_t *gate, int threshold_dbm, uint32_t lag_us);

/* Record a reading. Times must not go backwards. */
void rssi_gate_add(rssi_gate_t *gate, uint32_t time_us, int dbm);

/* True once a reading has been taken at or after end_us, so a pulse ending
 * then can be judged with all the evidence there will ever be. */
bool rssi_gate_covers(const rssi_gate_t *gate, uint32_t end_us);

/* Judge an ON pulse that lasted from start_us to end_us. */
gate_verdict_t rssi_gate_check(const rssi_gate_t *gate, uint32_t start_us, uint32_t end_us);

#endif /* RSSI_GATE_H */
