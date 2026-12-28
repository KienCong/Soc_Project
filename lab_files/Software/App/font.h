/* 5x7 font, characters ' ' to 'Z'. One byte per column, bit 0 is the top row. */
#ifndef FONT_H
#define FONT_H

#include <stdint.h>

#define FONT_FIRST      ' '
#define FONT_LAST       'Z'
#define FONT_COLUMNS    5u

extern const uint8_t FONT[FONT_LAST - FONT_FIRST + 1][FONT_COLUMNS];

#endif
