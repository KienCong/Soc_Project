/*
 * LOOK scheduling: keep serving requests in the travel direction and turn
 * around at the last one. Pure functions, no hardware and no state.
 *
 * Floors are numbered from 0. Bit n of a request mask is floor n.
 */
#ifndef SCHEDULER_H
#define SCHEDULER_H

#include <stdint.h>

typedef enum {
    DIR_NONE = 0,
    DIR_UP,
    DIR_DOWN
} direction_t;

#define FLOOR_BIT(floor)    (1u << (floor))
#define FLOOR_NONE          0xFFu

/* Direction to take from floor. A request for floor itself is ignored. */
direction_t scheduler_direction(uint32_t floor, direction_t current, uint32_t requests);

/* First requested floor beyond floor in the given direction, or FLOOR_NONE. */
uint32_t scheduler_next_stop(uint32_t floor, direction_t direction, uint32_t requests);

#endif
