#include "test.h"
#include "tx_budget.h"

static tx_budget_t budget;

static void starts_full_and_spends_down(void)
{
    tx_budget_init(&budget, 10, 4000, 0);

    CHECK(tx_budget_take(&budget, 0, 1500));
    CHECK(tx_budget_take(&budget, 0, 1500));
    CHECK(!tx_budget_take(&budget, 0, 1500)); /* only 1000 ms left */
    CHECK(tx_budget_take(&budget, 0, 1000));  /* a refusal spends nothing */
    CHECK(!tx_budget_take(&budget, 0, 1));    /* empty */
}

static void refills_at_the_duty_rate(void)
{
    tx_budget_init(&budget, 10, 4000, 0);
    CHECK(tx_budget_take(&budget, 0, 4000)); /* drain it */

    /* At 10 %, 5 seconds of waiting earns 500 ms of air time. */
    CHECK_EQ(tx_budget_wait_ms(&budget, 0, 500), 5000);
    CHECK(!tx_budget_take(&budget, 4990, 500));
    CHECK(tx_budget_take(&budget, 5000, 500));
}

static void never_exceeds_capacity(void)
{
    tx_budget_init(&budget, 10, 4000, 0);
    /* A week idle does not bank a week's worth of air time. */
    uint32_t a_week_ms = 7u * 24u * 3600u * 1000u;
    CHECK(tx_budget_take(&budget, a_week_ms, 4000));
    CHECK(!tx_budget_take(&budget, a_week_ms, 1));

    /* A cost bigger than the bucket can never be afforded. */
    CHECK_EQ(tx_budget_wait_ms(&budget, a_week_ms, 4001), UINT32_MAX);
}

static void keeps_fractions_of_a_millisecond(void)
{
    tx_budget_init(&budget, 10, 4000, 0);
    CHECK(tx_budget_take(&budget, 0, 4000));

    /* Poll every 5 ms, as a main loop might. Each step earns only 0.5 ms; a
     * version that rounded each step down would stay at zero forever. */
    for (uint32_t t = 5; t <= 1000; t += 5) {
        tx_budget_wait_ms(&budget, t, 0);
    }
    CHECK(tx_budget_take(&budget, 1000, 100));
    CHECK(!tx_budget_take(&budget, 1000, 1));
}

/* The property the whole module exists for: hammer the SEND button for an
 * hour and the transmitter is still on the air no more than 10 % of the time
 * (plus the one bucketful it started with). */
static void long_run_duty_cycle_holds(void)
{
    const uint32_t hour_ms = 3600u * 1000u;
    const uint32_t burst_ms = 430;
    uint32_t on_air_ms = 0;

    tx_budget_init(&budget, 10, 4000, 0);
    for (uint32_t t = 0; t < hour_ms; t += 50) {
        if (tx_budget_take(&budget, t, burst_ms)) {
            on_air_ms += burst_ms;
        }
    }
    CHECK(on_air_ms <= hour_ms / 10u + 4000u);
    CHECK(on_air_ms >= hour_ms / 10u - burst_ms); /* and it is not needlessly stingy */
}

static void works_across_timer_wraparound(void)
{
    uint32_t start = UINT32_MAX - 1000u;
    tx_budget_init(&budget, 10, 4000, start);
    CHECK(tx_budget_take(&budget, start, 4000));
    /* 5000 ms later the counter has wrapped past zero. */
    CHECK(tx_budget_take(&budget, start + 5000u, 500));
    CHECK(!tx_budget_take(&budget, start + 5000u, 1));
}

void test_tx_budget(void)
{
    starts_full_and_spends_down();
    refills_at_the_duty_rate();
    never_exceeds_capacity();
    keeps_fractions_of_a_millisecond();
    long_run_duty_cycle_holds();
    works_across_timer_wraparound();
}
