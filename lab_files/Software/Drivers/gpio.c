#include "gpio.h"
#include "soc.h"

#define GPIO_MASK   0xFFFFu

void gpio_init(void)
{
    gpio_write_outputs(0u);
}

uint32_t gpio_read_inputs(void)
{
    /* The input register needs one clock after DIR changes: drop one read. */
    (void)GPIO->DATA;
    return GPIO->DATA & GPIO_MASK;
}

void gpio_write_outputs(uint32_t value)
{
    /* DATA only accepts writes while DIR = 1. The output register keeps its
     * value afterwards, so the port normally stays in input mode. */
    GPIO->DIR = GPIO_DIR_OUTPUT;
    GPIO->DATA = value & GPIO_MASK;
    GPIO->DIR = GPIO_DIR_INPUT;
}
