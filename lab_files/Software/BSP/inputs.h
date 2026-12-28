/* Debounced switches and buttons. Bit positions are defined in board.h */
#ifndef INPUTS_H
#define INPUTS_H

#include <stdint.h>

void inputs_init(void);
void inputs_on_irq(void);           /* called from Switch_ISR */
void inputs_scan(void);             /* call every 10 ms */

uint32_t inputs_state(void);        /* debounced level */
uint32_t inputs_pressed(void);      /* bits that went 0 -> 1 in the last scan */

#endif
