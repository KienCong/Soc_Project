/* System tick driver (AHBTIMER, IRQ0) */
#ifndef TIMER_H
#define TIMER_H

#include <stdbool.h>
#include <stdint.h>

void timer_init(uint32_t period_ms);
void timer_on_irq(void);            /* called from Timer_ISR */

bool timer_tick_pending(void);      /* a tick has not been taken yet */
bool timer_take_tick(void);         /* take one tick, false if none is pending */

#endif
