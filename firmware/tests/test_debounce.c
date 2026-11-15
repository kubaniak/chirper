#include "debounce.h"
#include "test.h"

#define DEBOUNCE_MS 20
#define LONG_MS     1000

static debounce_t button;

/* Hold the raw input at `pressed` from `from_ms` to `to_ms`, sampling every
 * millisecond like the main loop would, and count the events produced. */
static void hold(bool pressed, uint32_t from_ms, uint32_t to_ms, int *shorts, int *longs)
{
    for (uint32_t t = from_ms; t < to_ms; t++) {
        press_t press = debounce_update(&button, pressed, t);
        if (press == PRESS_SHORT) {
            (*shorts)++;
        } else if (press == PRESS_LONG) {
            (*longs)++;
        }
    }
}

static void a_clean_tap_is_one_short_press(void)
{
    int shorts = 0, longs = 0;
    debounce_init(&button, DEBOUNCE_MS, LONG_MS);

    hold(false, 0, 100, &shorts, &longs);
    hold(true, 100, 250, &shorts, &longs);
    CHECK_EQ(shorts, 0); /* nothing is reported until release */
    hold(false, 250, 400, &shorts, &longs);

    CHECK_EQ(shorts, 1);
    CHECK_EQ(longs, 0);
}

static void a_bouncy_tap_is_still_one_press(void)
{
    int shorts = 0, longs = 0;
    debounce_init(&button, DEBOUNCE_MS, LONG_MS);

    /* Contact bounce on the way down: flickers for 8 ms... */
    for (uint32_t t = 100; t < 108; t++) {
        hold(t % 2 == 0, t, t + 1, &shorts, &longs);
    }
    hold(true, 108, 300, &shorts, &longs);
    /* ...and again on the way up. */
    for (uint32_t t = 300; t < 308; t++) {
        hold(t % 2 == 1, t, t + 1, &shorts, &longs);
    }
    hold(false, 308, 500, &shorts, &longs);

    CHECK_EQ(shorts, 1);
    CHECK_EQ(longs, 0);
}

static void a_brief_spike_is_ignored(void)
{
    int shorts = 0, longs = 0;
    debounce_init(&button, DEBOUNCE_MS, LONG_MS);

    hold(false, 0, 100, &shorts, &longs);
    hold(true, 100, 110, &shorts, &longs); /* 10 ms: shorter than the debounce time */
    hold(false, 110, 300, &shorts, &longs);

    CHECK_EQ(shorts, 0);
    CHECK_EQ(longs, 0);
}

static void a_hold_is_one_long_press_and_no_short(void)
{
    int shorts = 0, longs = 0;
    debounce_init(&button, DEBOUNCE_MS, LONG_MS);

    hold(true, 0, 3000, &shorts, &longs);
    CHECK_EQ(longs, 1); /* reported once, while still held */
    hold(false, 3000, 3200, &shorts, &longs);

    CHECK_EQ(longs, 1);
    CHECK_EQ(shorts, 0); /* releasing after a long press is not also a short one */
}

static void works_across_timer_wraparound(void)
{
    int shorts = 0, longs = 0;
    debounce_init(&button, DEBOUNCE_MS, LONG_MS);

    /* The millisecond counter overflows after 49 days. Press across it. */
    uint32_t start = UINT32_MAX - 50u;
    debounce_update(&button, false, start);
    for (uint32_t i = 1; i <= 150; i++) {
        press_t press = debounce_update(&button, i <= 100, start + i);
        shorts += press == PRESS_SHORT;
    }
    CHECK_EQ(shorts, 1);
    (void)longs;
}

void test_debounce(void)
{
    a_clean_tap_is_one_short_press();
    a_bouncy_tap_is_still_one_press();
    a_brief_spike_is_ignored();
    a_hold_is_one_long_press_and_no_short();
    works_across_timer_wraparound();
}
