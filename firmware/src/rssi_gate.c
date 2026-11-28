#include "rssi_gate.h"

#define HISTORY_MASK (RSSI_GATE_HISTORY - 1u)

/*
 * "Is time a before time b?" The microsecond clock wraps around every 71
 * minutes, so `a < b` is wrong near a wrap. The difference, read as a signed
 * number, is right as long as the two times are within 35 minutes of each
 * other: the same trick as the millisecond timeout in app.c.
 */
static bool time_before(uint32_t a, uint32_t b)
{
    return (int32_t)(a - b) < 0;
}

void rssi_gate_init(rssi_gate_t *gate, int threshold_dbm, uint32_t lag_us)
{
    gate->next = 0;
    gate->count = 0;
    gate->threshold_dbm = threshold_dbm;
    gate->lag_us = lag_us;
}

void rssi_gate_add(rssi_gate_t *gate, uint32_t time_us, int dbm)
{
    gate->time_us[gate->next] = time_us;
    gate->dbm[gate->next] = (int16_t)dbm;
    gate->next = (uint16_t)((gate->next + 1u) & HISTORY_MASK);
    if (gate->count < RSSI_GATE_HISTORY) {
        gate->count++;
    }
}

bool rssi_gate_covers(const rssi_gate_t *gate, uint32_t end_us)
{
    if (gate->count == 0) {
        return false;
    }
    uint32_t newest = gate->time_us[(gate->next - 1u) & HISTORY_MASK];
    return !time_before(newest, end_us);
}

gate_verdict_t rssi_gate_check(const rssi_gate_t *gate, uint32_t start_us, uint32_t end_us)
{
    uint32_t from_us = start_us + gate->lag_us;
    bool any = false;

    /* Newest to oldest, stopping once we are before the pulse began. */
    for (unsigned n = 0; n < gate->count; n++) {
        unsigned i = (gate->next - 1u - n) & HISTORY_MASK;
        uint32_t t = gate->time_us[i];
        if (time_before(t, from_us)) {
            break;
        }
        if (time_before(end_us, t)) {
            continue; /* taken after the pulse ended */
        }
        if (gate->dbm[i] >= gate->threshold_dbm) {
            return GATE_CARRIER;
        }
        any = true;
    }
    return any ? GATE_NOISE : GATE_UNKNOWN;
}
