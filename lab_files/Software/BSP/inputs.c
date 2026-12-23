#include "inputs.h"
#include "board.h"
#include "gpio.h"
#include "soc.h"

#define DEBOUNCE_SCANS      3u      /* stable for 30 ms */
#define IRQ_WINDOW_SCANS    10u     /* sample the call switches for 100 ms after IRQ3 */

static volatile uint8_t irq_flag;   /* set by Switch_ISR */
static uint8_t irq_window;
static uint8_t counter[IN_COUNT];
static uint32_t state;
static uint32_t pressed;

void inputs_init(void)
{
    /* A switch that is already on at power-up is not a new call. */
    state = gpio_read_inputs();
    nvic_enable_irq(IRQN_SWITCH);
}

void inputs_on_irq(void)
{
    irq_flag = 1u;
}

void inputs_scan(void)
{
    uint32_t raw = gpio_read_inputs();
    uint32_t changed;
    uint32_t i;

    /* Call switches are interrupt driven: they are only examined after IRQ3.
     * The other inputs have no interrupt and are examined at every scan. */
    if (irq_flag != 0u) {
        irq_flag = 0u;
        irq_window = IRQ_WINDOW_SCANS;
    }
    if (irq_window != 0u) {
        irq_window--;
    } else {
        raw = (raw & ~IN_IRQ_MASK) | (state & IN_IRQ_MASK);
    }

    changed = raw ^ state;
    pressed = 0u;
    for (i = 0u; i < IN_COUNT; i++) {
        uint32_t bit = 1u << i;

        if ((changed & bit) == 0u) {
            counter[i] = 0u;
        } else if (++counter[i] >= DEBOUNCE_SCANS) {
            counter[i] = 0u;
            state ^= bit;
            pressed |= state & bit;
        }
    }
}

uint32_t inputs_state(void)
{
    return state;
}

uint32_t inputs_pressed(void)
{
    return pressed;
}
