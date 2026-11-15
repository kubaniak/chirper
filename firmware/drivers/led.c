#include "led.h"

#include "pico/stdlib.h"

/*
 * PICO_DEFAULT_LED_PIN comes from the SDK's description of the board you
 * build for (GPIO25 on a plain Pico). The Pico W has no such pin - its LED
 * hangs off the Wi-Fi chip - so there the LED is simply compiled out and
 * everything else still works.
 */

void led_init(void)
{
#ifdef PICO_DEFAULT_LED_PIN
    gpio_init(PICO_DEFAULT_LED_PIN);
    gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
#endif
}

void led_set(bool on)
{
#ifdef PICO_DEFAULT_LED_PIN
    gpio_put(PICO_DEFAULT_LED_PIN, on);
#else
    (void)on;
#endif
}
