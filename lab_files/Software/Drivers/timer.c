#include "timer.h"
#include "soc.h"

static volatile uint32_t tick_count;    /* written by the ISR only */
static uint32_t ticks_taken;            /* written by the main loop only */

void timer_init(uint32_t period_ms)
{
    TIMER->CTRL = 0u;
    TIMER->LOAD = (SOC_HCLK_HZ / 1000u) * period_ms - 1u;
    TIMER->CLEAR = 1u;
    TIMER->CLEAR = 0u;
    TIMER->CTRL = TIMER_CTRL_ENABLE | TIMER_CTRL_PERIODIC;
    nvic_enable_irq(IRQN_TIMER);
}

void timer_on_irq(void)
{
    /* CLEAR is not self-clearing: left at 1 it would cut the next interrupt
     * request down to a single clock pulse. */
    TIMER->CLEAR = 1u;
    TIMER->CLEAR = 0u;
    tick_count++;
}

bool timer_tick_pending(void)
{
    return tick_count != ticks_taken;
}

bool timer_take_tick(void)
{
    if (!timer_tick_pending()) {
        return false;
    }
    ticks_taken++;
    return true;
}
