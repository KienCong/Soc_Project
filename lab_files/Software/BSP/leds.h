/* Board LEDs. Bit positions are defined in board.h */
#ifndef LEDS_H
#define LEDS_H

#include <stdint.h>

void leds_set(uint32_t value);

#endif
