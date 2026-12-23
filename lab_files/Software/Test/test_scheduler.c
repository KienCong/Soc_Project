/* Unit tests: LOOK algorithm (App/scheduler.c). Floors are numbered from 0. */
#include <stddef.h>
#include "config.h"
#include "scheduler.h"
#include "test.h"

#define F1  FLOOR_BIT(0)
#define F2  FLOOR_BIT(1)
#define F3  FLOOR_BIT(2)
#define F4  FLOOR_BIT(3)

/* Serve all requests; returns the distance and counts the reversals. */
static unsigned travel(unsigned floor, direction_t dir, unsigned requests,
                       unsigned *order, unsigned *reversals)
{
    unsigned distance = 0;
    unsigned stops = 0;

    *reversals = 0;
    requests &= ~FLOOR_BIT(floor);
    while (requests != 0) {
        direction_t next = scheduler_direction(floor, dir, requests);
        unsigned stop = scheduler_next_stop(floor, next, requests);

        CHECK(next != DIR_NONE);
        CHECK(stop < FLOOR_COUNT);
        if (next == DIR_NONE || stop >= FLOOR_COUNT) {
            return distance;
        }
        if (dir != DIR_NONE && next != dir) {
            (*reversals)++;
        }
        distance += (stop > floor) ? stop - floor : floor - stop;
        floor = stop;
        dir = next;
        requests &= ~FLOOR_BIT(floor);
        if (order != NULL) {
            order[stops] = floor;
        }
        stops++;
    }
    return distance;
}

static void no_request(void)
{
    CHECK_EQ(scheduler_direction(1, DIR_NONE, 0), DIR_NONE);
    CHECK_EQ(scheduler_direction(1, DIR_UP, 0), DIR_NONE);
    CHECK_EQ(scheduler_direction(1, DIR_UP, F2), DIR_NONE);    /* own floor only */
    CHECK_EQ(scheduler_next_stop(1, DIR_NONE, F1 | F4), FLOOR_NONE);
}

static void one_side(void)
{
    CHECK_EQ(scheduler_direction(1, DIR_UP, F1), DIR_DOWN);
    CHECK_EQ(scheduler_direction(1, DIR_DOWN, F4), DIR_UP);
    CHECK_EQ(scheduler_direction(3, DIR_UP, F1), DIR_DOWN);
    CHECK_EQ(scheduler_direction(0, DIR_DOWN, F2), DIR_UP);
}

static void keep_direction(void)
{
    CHECK_EQ(scheduler_direction(1, DIR_UP, F1 | F4), DIR_UP);
    CHECK_EQ(scheduler_direction(2, DIR_DOWN, F1 | F4), DIR_DOWN);
}

static void from_rest(void)
{
    CHECK_EQ(scheduler_direction(1, DIR_NONE, F1 | F4), DIR_DOWN);  /* 1 floor against 2 */
    CHECK_EQ(scheduler_direction(2, DIR_NONE, F1 | F4), DIR_UP);
    CHECK_EQ(scheduler_direction(1, DIR_NONE, F1 | F3), DIR_UP);    /* equal: up */
}

static void next_stop(void)
{
    CHECK_EQ(scheduler_next_stop(0, DIR_UP, F1 | F3 | F4), 2);
    CHECK_EQ(scheduler_next_stop(3, DIR_DOWN, F1 | F3 | F4), 2);
    CHECK_EQ(scheduler_next_stop(2, DIR_UP, F1 | F3), FLOOR_NONE);
}

static void assignment_example(void)
{
    unsigned order[FLOOR_COUNT] = { 0 };
    unsigned reversals;

    CHECK_EQ(travel(0, DIR_NONE, F4 | F2 | F3, order, &reversals), 3);
    CHECK_EQ(order[0], 1);
    CHECK_EQ(order[1], 2);
    CHECK_EQ(order[2], 3);
    CHECK_EQ(reversals, 0);
}

static void all_combinations(void)
{
    for (unsigned floor = 0; floor < FLOOR_COUNT; floor++) {
        for (int dir = DIR_NONE; dir <= DIR_DOWN; dir++) {
            for (unsigned requests = 0; requests < (1u << FLOOR_COUNT); requests++) {
                unsigned reversals;
                unsigned distance = travel(floor, (direction_t)dir, requests, NULL, &reversals);

                CHECK(reversals <= 1);
                CHECK(distance <= 2 * (FLOOR_COUNT - 1));
            }
        }
    }
}

const test_case_t SCHEDULER_TESTS[] = {
    { "SCH-01", "No request: no direction, no stop",                    no_request },
    { "SCH-02", "Requests on one side only: go there",                  one_side },
    { "SCH-03", "Requests on both sides: keep the direction",           keep_direction },
    { "SCH-04", "Starting from rest: nearest request first",            from_rest },
    { "SCH-05", "Next stop is the nearest one in the direction",        next_stop },
    { "SCH-06", "Assignment example 4,2,3 from floor 1: 3 floors",      assignment_example },
    { "SCH-07", "All 192 combinations: all served, at most one turn",   all_combinations },
    { NULL, NULL, NULL }
};
