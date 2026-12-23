/*
 * UART driver (AHBUART, IRQ1), 19200 baud 8N1.
 * Reception is interrupt driven. The UART has no TX interrupt, so transmitted
 * data is buffered and moved to the FIFO from the 10 ms tick. No function
 * here ever waits for the serial line.
 */
#ifndef UART_H
#define UART_H

#include <stdbool.h>
#include <stdint.h>

void uart_init(void);
void uart_on_irq(void);             /* called from UART_ISR */
void uart_on_tick(void);            /* called from Timer_ISR, every 10 ms */

bool uart_get_char(char *c);        /* false if nothing was received */
void uart_put_char(char c);         /* dropped if the buffer is full */
uint32_t uart_tx_free(void);        /* free space in the transmit buffer */

#endif
