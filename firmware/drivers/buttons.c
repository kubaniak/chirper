#include "buttons.h"

#include "board.h"
#include "config.h"
#include "pico/stdlib.h"

/* Indexed by button_id_t, so the order here must match the enum. */
static const uint8_t button_pins[BUTTON_COUNT] = {
    [BUTTON_CAPTURE] = PIN_BUTTON_CAPTURE,
    [BUTTON_SEND] = PIN_BUTTON_SEND,
    [BUTTON_MENU] = PIN_BUTTON_MENU,
};

static debounce_t debouncers[BUTTON_COUNT];

void buttons_init(void)
{
    for (int i = 0; i < BUTTON_COUNT; i++) {
        gpio_init(button_pins[i]);
        gpio_set_dir(button_pins[i], GPIO_IN);
        /* The button shorts the pin to GND when pressed. The pull-up gives
         * the pin a defined level (high) the rest of the time; without it
         * the pin would float and read random values. */
        gpio_pull_up(button_pins[i]);
        debounce_init(&debouncers[i], BUTTON_DEBOUNCE_MS, BUTTON_LONG_PRESS_MS);
    }
}

bool buttons_poll(button_event_t *event)
{
    uint32_t now_ms = to_ms_since_boot(get_absolute_time());

    for (int i = 0; i < BUTTON_COUNT; i++) {
        bool raw_pressed = !gpio_get(button_pins[i]); /* active low */
        press_t press = debounce_update(&debouncers[i], raw_pressed, now_ms);
        if (press != PRESS_NONE) {
            event->button = (button_id_t)i;
            event->press = press;
            return true;
        }
    }
    return false;
}
