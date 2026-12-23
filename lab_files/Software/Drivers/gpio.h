/*
 * GPIO driver (AHBGPIO). LEDs and switches share one data register that is
 * switched by DIR, so these functions must be called from the main loop only.
 */
#ifndef GPIO_H
#define GPIO_H

#include <stdint.h>

void gpio_init(void);
uint32_t gpio_read_inputs(void);
void gpio_write_outputs(uint32_t value);

#endif
