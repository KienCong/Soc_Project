/*
 * Interrupt service routines, referenced by the vector table in cm0dsasm.s.
 * All interrupts keep the reset priority, so they never nest.
 */
#include "timer.h"
#include "uart.h"
#include "inputs.h"

void Timer_ISR(void);
void UART_ISR(void);
void Switch_ISR(void);

/* IRQ0: 10 ms system tick */
void Timer_ISR(void)
{
    timer_on_irq();
    uart_on_tick();
}

/* IRQ1: characters received from the PC */
void UART_ISR(void)
{
    uart_on_irq();
}

/* IRQ3: one of SW0-SW3 changed */
void Switch_ISR(void)
{
    inputs_on_irq();
}
