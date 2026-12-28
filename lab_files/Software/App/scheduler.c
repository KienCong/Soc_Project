#include "scheduler.h"
#include "config.h"

uint32_t scheduler_next_stop(uint32_t floor, direction_t direction, uint32_t requests)
{
    uint32_t f = floor;

    if (direction == DIR_UP) {
        while (++f < FLOOR_COUNT) {
            if ((requests & FLOOR_BIT(f)) != 0u) {
                return f;
            }
        }
    } else if (direction == DIR_DOWN) {
        while (f > 0u) {
            f--;
            if ((requests & FLOOR_BIT(f)) != 0u) {
                return f;
            }
        }
    }
    return FLOOR_NONE;
}

direction_t scheduler_direction(uint32_t floor, direction_t current, uint32_t requests)
{
    uint32_t above = scheduler_next_stop(floor, DIR_UP, requests);
    uint32_t below = scheduler_next_stop(floor, DIR_DOWN, requests);

    if (above == FLOOR_NONE && below == FLOOR_NONE) {
        return DIR_NONE;
    }
    if (above == FLOOR_NONE) {
        return DIR_DOWN;
    }
    if (below == FLOOR_NONE) {
        return DIR_UP;
    }
    /* Requests on both sides: do not turn around. */
    if (current != DIR_NONE) {
        return current;
    }
    /* Starting from rest: go to the nearest request first. */
    return (above - floor <= floor - below) ? DIR_UP : DIR_DOWN;
}
