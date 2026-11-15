/*
 * tx_budget.h - limits how much of the time Chirper may spend transmitting.
 *
 * License-free bands are shared, and the rules keep them usable by capping
 * each device's "duty cycle": the fraction of time it is on the air (10 % on
 * the EU 433 MHz band at our power class). This enforces that in firmware.
 *
 * The method is a "token bucket", a pattern you will meet again anywhere
 * something has to be rate-limited:
 *
 *   - There is a bucket of air-time credit, measured in milliseconds.
 *   - Credit drips in steadily: at 10 %, 1 ms of credit per 10 ms of real time.
 *   - The bucket has a maximum size; credit beyond that is lost.
 *   - Transmitting for N ms costs N ms of credit. Not enough credit? Refused.
 *
 * So over any long stretch the on-air share cannot exceed the drip rate,
 * while a full bucket still lets you send a few captures back to back.
 *
 * Pure logic, no hardware: tested by tests/test_tx_budget.c.
 */
#ifndef TX_BUDGET_H
#define TX_BUDGET_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t duty_percent;
    uint32_t capacity_ms;

    uint32_t credit_ms;      /* air time available right now */
    uint32_t last_update_ms; /* when credit was last topped up */
    uint32_t fraction;       /* leftover hundredths of a ms, so no credit is lost to rounding */
} tx_budget_t;

/* Starts with a full bucket. */
void tx_budget_init(tx_budget_t *budget, uint32_t duty_percent, uint32_t capacity_ms,
                    uint32_t now_ms);

/* Try to spend `cost_ms` of air time. Returns false (and spends nothing) if
 * there is not enough credit. */
bool tx_budget_take(tx_budget_t *budget, uint32_t now_ms, uint32_t cost_ms);

/* How long until `cost_ms` could be afforded. 0 = now. */
uint32_t tx_budget_wait_ms(tx_budget_t *budget, uint32_t now_ms, uint32_t cost_ms);

#endif /* TX_BUDGET_H */
