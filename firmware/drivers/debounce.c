#include "debounce.h"

void debounce_init(debounce_t *d, uint32_t debounce_ms, uint32_t long_press_ms)
{
    d->debounce_ms = debounce_ms;
    d->long_press_ms = long_press_ms;
    d->stable = false;
    d->last_raw = false;
    d->changed_at_ms = 0;
    d->pressed_at_ms = 0;
    d->long_reported = false;
}

press_t debounce_update(debounce_t *d, bool raw_pressed, uint32_t now_ms)
{
    /* Every flicker of the raw input restarts the stopwatch. */
    if (raw_pressed != d->last_raw) {
        d->last_raw = raw_pressed;
        d->changed_at_ms = now_ms;
    }

    /* Only once the input has disagreed with our belief for long enough do
     * we change our mind. */
    if (raw_pressed != d->stable && now_ms - d->changed_at_ms >= d->debounce_ms) {
        d->stable = raw_pressed;
        if (d->stable) {
            d->pressed_at_ms = now_ms;
            d->long_reported = false;
        } else if (!d->long_reported) {
            return PRESS_SHORT;
        }
    }

    if (d->stable && !d->long_reported && now_ms - d->pressed_at_ms >= d->long_press_ms) {
        d->long_reported = true;
        return PRESS_LONG;
    }
    return PRESS_NONE;
}
