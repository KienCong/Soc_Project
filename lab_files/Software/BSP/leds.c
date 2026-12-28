#include "leds.h"
#include "gpio.h"

void leds_set(uint32_t value)
{
    static uint32_t shown;          /* gpio_init() switches all LEDs off */

    /* Writing turns the GPIO port around, so only do it on a change. */
    if (value != shown) {
        shown = value;
        gpio_write_outputs(value);
    }
}
