#include "tx_budget.h"

void tx_budget_init(tx_budget_t *budget, uint32_t duty_percent, uint32_t capacity_ms,
                    uint32_t now_ms)
{
    budget->duty_percent = duty_percent;
    budget->capacity_ms = capacity_ms;
    budget->credit_ms = capacity_ms;
    budget->last_update_ms = now_ms;
    budget->fraction = 0;
}

/* Add the credit earned since the last call. */
static void top_up(tx_budget_t *budget, uint32_t now_ms)
{
    uint32_t elapsed_ms = now_ms - budget->last_update_ms;
    budget->last_update_ms = now_ms;

    /* Enough time to fill the bucket from empty? Then it is simply full.
     * (Checking first also keeps the multiplication below from overflowing
     * after the device has sat idle for days.) */
    uint32_t fill_time_ms = budget->capacity_ms * 100u / budget->duty_percent;
    if (elapsed_ms >= fill_time_ms) {
        budget->credit_ms = budget->capacity_ms;
        budget->fraction = 0;
        return;
    }

    /* Work in hundredths of a millisecond so that, say, 15 ms at 10 % earns
     * 1.5 ms and the half is carried over rather than thrown away. */
    uint32_t earned = elapsed_ms * budget->duty_percent + budget->fraction;
    budget->credit_ms += earned / 100u;
    budget->fraction = earned % 100u;

    if (budget->credit_ms >= budget->capacity_ms) {
        budget->credit_ms = budget->capacity_ms;
        budget->fraction = 0;
    }
}

bool tx_budget_take(tx_budget_t *budget, uint32_t now_ms, uint32_t cost_ms)
{
    top_up(budget, now_ms);
    if (cost_ms > budget->credit_ms) {
        return false;
    }
    budget->credit_ms -= cost_ms;
    return true;
}

uint32_t tx_budget_wait_ms(tx_budget_t *budget, uint32_t now_ms, uint32_t cost_ms)
{
    top_up(budget, now_ms);
    if (cost_ms <= budget->credit_ms) {
        return 0;
    }
    if (cost_ms > budget->capacity_ms) {
        return UINT32_MAX; /* can never be afforded */
    }
    uint32_t missing_ms = cost_ms - budget->credit_ms;
    return missing_ms * 100u / budget->duty_percent;
}
