/* OLED screens (128x32) */
#ifndef DISPLAY_H
#define DISPLAY_H

#include "elevator.h"

void display_update(const elevator_t *e);       /* draw one frame */

#endif
