#include "rssi_gate.h"
#include "test.h"

#define THRESHOLD (-78)
#define LAG       100

static rssi_gate_t gate;

/* Readings every 60 us from `from` to `to`, all at one strength. */
static void readings(uint32_t from, uint32_t to, int dbm)
{
    for (uint32_t t = from; (int32_t)(to - t) >= 0; t += 60) {
        rssi_gate_add(&gate, t, dbm);
    }
}

static void a_real_pulse_is_kept(void)
{
    rssi_gate_init(&gate, THRESHOLD, LAG);
    readings(1000, 2000, -100); /* silence */
    readings(2010, 2400, -45);  /* a 350 us pulse from 2000 to 2350 */
    readings(2410, 3000, -100);
    CHECK_EQ(rssi_gate_check(&gate, 2000, 2350), GATE_CARRIER);
}

static void a_noise_blip_is_caught(void)
{
    rssi_gate_init(&gate, THRESHOLD, LAG);
    readings(1000, 5000, -98); /* silence the whole time */
    CHECK_EQ(rssi_gate_check(&gate, 3000, 3300), GATE_NOISE);
}

static void no_readings_means_no_verdict(void)
{
    rssi_gate_init(&gate, THRESHOLD, LAG);
    CHECK_EQ(rssi_gate_check(&gate, 3000, 3300), GATE_UNKNOWN);

    rssi_gate_add(&gate, 1000, -100);
    rssi_gate_add(&gate, 5000, -100); /* nothing taken during the pulse */
    CHECK_EQ(rssi_gate_check(&gate, 3000, 3300), GATE_UNKNOWN);
}

static void readings_in_the_lag_do_not_count(void)
{
    /* The RSSI is still showing the silence just after the carrier comes
     * on. A weak reading there is not evidence of noise. */
    rssi_gate_init(&gate, THRESHOLD, LAG);
    rssi_gate_add(&gate, 1900, -100);
    rssi_gate_add(&gate, 2030, -100); /* 30 us into the pulse: inside the lag */
    rssi_gate_add(&gate, 2500, -100); /* after it */
    CHECK_EQ(rssi_gate_check(&gate, 2000, 2350), GATE_UNKNOWN);

    rssi_gate_init(&gate, THRESHOLD, LAG);
    rssi_gate_add(&gate, 2030, -100);
    rssi_gate_add(&gate, 2200, -50); /* after the lag: the real carrier */
    CHECK_EQ(rssi_gate_check(&gate, 2000, 2350), GATE_CARRIER);
}

static void knows_when_a_pulse_can_be_judged(void)
{
    rssi_gate_init(&gate, THRESHOLD, LAG);
    CHECK(!rssi_gate_covers(&gate, 2000));
    rssi_gate_add(&gate, 1990, -100);
    CHECK(!rssi_gate_covers(&gate, 2000));
    rssi_gate_add(&gate, 2000, -100);
    CHECK(rssi_gate_covers(&gate, 2000));
}

static void survives_the_clock_wrapping(void)
{
    /* time_us_32() wraps from 4294967295 to 0 every 71 minutes. */
    rssi_gate_init(&gate, THRESHOLD, LAG);
    uint32_t start = 0xFFFFFF00u;
    readings(start, start + 1000u, -100);
    CHECK_EQ(rssi_gate_check(&gate, start + 300u, start + 650u), GATE_NOISE);
    CHECK(rssi_gate_covers(&gate, start + 650u));

    rssi_gate_add(&gate, start + 1100u, -40);
    CHECK_EQ(rssi_gate_check(&gate, start + 900u, start + 1200u), GATE_CARRIER);
}

static void forgets_old_readings(void)
{
    rssi_gate_init(&gate, THRESHOLD, LAG);
    rssi_gate_add(&gate, 1000, -40); /* strong, but long ago */
    readings(1060, 1060 + 60 * RSSI_GATE_HISTORY, -100);
    /* The strong reading has been pushed out of the history. */
    CHECK_EQ(rssi_gate_check(&gate, 900, 1100), GATE_UNKNOWN);
    CHECK_EQ(gate.count, RSSI_GATE_HISTORY);
}

void test_rssi_gate(void)
{
    a_real_pulse_is_kept();
    a_noise_blip_is_caught();
    no_readings_means_no_verdict();
    readings_in_the_lag_do_not_count();
    knows_when_a_pulse_can_be_judged();
    survives_the_clock_wrapping();
    forgets_old_readings();
}
