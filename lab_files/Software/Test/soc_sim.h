/*
 * Register-level model of the SoC. The real firmware, including the drivers
 * and the main loop, runs unmodified on top of it.
 *
 * A test controls the time: the firmware only runs inside sim_run_ms().
 * Wrong register use (for example an LED write while DIR = 0, or filling the
 * UART FIFO, which would stall the bus) ends the test with a failure.
 */
#ifndef SOC_SIM_H
#define SOC_SIM_H

#include <stdint.h>

/* Which bits of the GPIO port are connected in the RTL */
#define WIRING_FULL_IN      0x1FFFu     /* mapping of board.h */
#define WIRING_FULL_OUT     0x00FFu
#define WIRING_CURRENT_IN   0x001Fu     /* AHBLITE_SYS.v today: SW0-SW4 */
#define WIRING_CURRENT_OUT  0x000Fu     /* LED0-LED3 */

void sim_start(uint32_t wiring_in, uint32_t wiring_out, uint32_t initial_inputs);
void sim_run_ms(double ms);

void sim_set_inputs(uint32_t bits);     /* board.h bit positions */
void sim_uart_send(const char *text);   /* typed on the PC */

uint32_t sim_leds(void);
const char *sim_uart_output(void);      /* received by the PC since the last clear */
void sim_uart_clear(void);
const char *sim_oled_text(unsigned page);   /* text recognised on one OLED line */
unsigned sim_oled_frames(void);

#endif
