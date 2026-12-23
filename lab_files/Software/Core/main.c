/*
 * Smart Elevator Control System - ARM Cortex-M0 SoC on ZedBoard
 *
 * main() only starts the system and runs the main loop:
 *   Core/     startup, interrupts, SoC registers
 *   Drivers/  one driver per AHB peripheral
 *   BSP/      board pin mapping, switches/buttons, LEDs
 *   App/      elevator logic, UART console, OLED screens
 */
#include "app.h"
#include "cpu_ops.h"
#include "timer.h"

int main(void)
{
    app_init();
    cpu_irq_enable();

    for (;;) {
        while (timer_take_tick()) {
            app_tick();
        }
        app_background();

        /* Check again with interrupts masked, otherwise a tick arriving just
         * before WFI would only be handled one period later. */
        cpu_irq_disable();
        if (!timer_tick_pending()) {
            cpu_wait_for_irq();
        }
        cpu_irq_enable();
    }
}
