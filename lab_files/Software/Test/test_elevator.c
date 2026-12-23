/* Unit tests: elevator state machine (App/elevator.c), without hardware.
 * Floors are numbered from 0, one tick is 10 ms. */
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include "config.h"
#include "elevator.h"
#include "test.h"

static struct { event_t event; uint32_t arg; } events[256];
static unsigned event_count;

static void record_event(event_t event, uint32_t arg)
{
    if (event_count < 256u) {
        events[event_count].event = event;
        events[event_count].arg = arg;
    }
    event_count++;
}

static unsigned count_events(event_t event, uint32_t arg)
{
    unsigned n = 0;

    for (unsigned i = 0; i < event_count && i < 256u; i++) {
        n += events[i].event == event && events[i].arg == arg;
    }
    return n;
}

/* Floors of all EVENT_ARRIVE as text, for example "2 3 4" (shown from 1) */
static const char *arrivals(void)
{
    static char text[64];
    char *p = text;

    *p = '\0';
    for (unsigned i = 0; i < event_count && i < 256u; i++) {
        if (events[i].event == EVENT_ARRIVE && p < text + 60) {
            if (p != text) *p++ = ' ';
            *p++ = (char)('1' + events[i].arg);
            *p = '\0';
        }
    }
    return text;
}

static const elevator_t *e;

static void start(void)
{
    elevator_init(record_event);
    e = elevator_get();
}

static void run(unsigned ticks)
{
    while (ticks-- != 0) {
        elevator_tick();
    }
}

/* Run until the state is reached; returns the number of ticks. */
static unsigned run_to(elevator_state_t state)
{
    unsigned n = 0;

    while (e->state != state && n < 10000u) {
        elevator_tick();
        n++;
    }
    CHECK_EQ(e->state, state);
    return n;
}

static void initial_state(void)
{
    start();
    run(500);
    CHECK_EQ(e->state, ELEV_IDLE);
    CHECK_EQ(e->floor, 0);
    CHECK_EQ(e->door, 0);
    CHECK_EQ(e->target, FLOOR_NONE);
    CHECK_EQ(event_count, 0);
}

static void single_trip_timing(void)
{
    start();
    CHECK_EQ(elevator_request(2), RESULT_OK);
    CHECK_EQ(e->target, 2);
    CHECK_EQ(run_to(ELEV_MOVING), 1);
    CHECK_EQ(e->direction, DIR_UP);
    CHECK_EQ(run_to(ELEV_DOOR_OPENING), 2 * TRAVEL_TICKS);
    CHECK_EQ(e->floor, 2);
    CHECK_EQ(run_to(ELEV_DOOR_OPEN), DOOR_MOVE_TICKS);
    CHECK_EQ(run_to(ELEV_DOOR_CLOSING), DOOR_HOLD_TICKS);
    CHECK_EQ(run_to(ELEV_IDLE), DOOR_MOVE_TICKS);
    CHECK_EQ(e->requests, 0);
    CHECK_EQ(count_events(EVENT_PASS, 1), 1);
    run(1);
    CHECK_EQ(e->direction, DIR_NONE);
}

static void request_current_floor(void)
{
    start();
    CHECK_EQ(elevator_request(0), RESULT_OK);
    run_to(ELEV_DOOR_OPEN);
    CHECK_EQ(e->requests, 0);
    CHECK_EQ(e->stats.floors_travelled, 0);
}

static void invalid_and_duplicate(void)
{
    start();
    CHECK_EQ(elevator_request(4), RESULT_INVALID_FLOOR);
    CHECK_EQ(elevator_request(FLOOR_NONE), RESULT_INVALID_FLOOR);
    CHECK_EQ(elevator_request(3), RESULT_OK);
    CHECK_EQ(elevator_request(3), RESULT_ALREADY_SET);
    CHECK_EQ(e->stats.requests, 1);
}

static void pick_up_on_the_way(void)
{
    start();
    elevator_request(3);
    run(100);
    elevator_request(1);        /* still below floor 2 */
    CHECK_EQ(e->target, 1);
    run(5000);
    CHECK(strcmp(arrivals(), "2 4") == 0);
}

static void request_behind_waits(void)
{
    start();
    elevator_request(1);
    run_to(ELEV_DOOR_OPEN);
    elevator_request(3);
    run_to(ELEV_MOVING);
    run(10);
    elevator_request(0);        /* behind the cabin */
    elevator_request(2);        /* ahead of it */
    run(10000);
    CHECK(strcmp(arrivals(), "2 3 4 1") == 0);
}

static void overload_keeps_door_open(void)
{
    start();
    elevator_request(1);
    run_to(ELEV_DOOR_OPEN);
    elevator_request(3);
    elevator_set_conditions(SOURCE_SWITCH, COND_OVERLOAD);
    run(5000);
    CHECK_EQ(e->state, ELEV_DOOR_OPEN);
    CHECK_EQ(elevator_close_door(), RESULT_DOOR_BLOCKED);
    elevator_set_conditions(SOURCE_SWITCH, 0);
    CHECK_EQ(run_to(ELEV_DOOR_CLOSING), DOOR_HOLD_TICKS);
    run_to(ELEV_MOVING);
    CHECK_EQ(e->target, 3);
}

static void overload_before_departure(void)
{
    start();
    elevator_set_conditions(SOURCE_SWITCH, COND_OVERLOAD);
    elevator_request(3);
    run(3000);
    CHECK_EQ(e->state, ELEV_DOOR_OPEN);
    CHECK_EQ(e->floor, 0);
    CHECK_EQ(e->requests, FLOOR_BIT(3));
}

static void overload_while_moving(void)
{
    start();
    elevator_request(2);
    run(50);
    elevator_set_conditions(SOURCE_SWITCH, COND_OVERLOAD);
    run(3000);
    CHECK_EQ(e->floor, 2);
    CHECK_EQ(e->state, ELEV_DOOR_OPEN);
}

static void obstacle_reopens_door(void)
{
    start();
    elevator_request(0);
    run_to(ELEV_DOOR_CLOSING);
    run(40);
    CHECK_EQ(e->door, DOOR_MOVE_TICKS - 40);
    elevator_set_conditions(SOURCE_SWITCH, COND_OBSTACLE);
    run(1);
    CHECK_EQ(e->state, ELEV_DOOR_OPENING);
    CHECK_EQ(run_to(ELEV_DOOR_OPEN), 40);   /* only the part already closed */
    run(5000);
    CHECK_EQ(e->state, ELEV_DOOR_OPEN);
    elevator_set_conditions(SOURCE_SWITCH, 0);
    run_to(ELEV_IDLE);
    CHECK_EQ(e->door, 0);
}

static void request_reopens_door(void)
{
    start();
    elevator_request(0);
    run_to(ELEV_DOOR_CLOSING);
    run(10);
    elevator_request(0);
    run(1);
    CHECK_EQ(e->state, ELEV_DOOR_OPENING);
    run(1);
    CHECK_EQ(e->requests, 0);
}

static void manual_door(void)
{
    start();
    CHECK_EQ(elevator_open_door(), RESULT_OK);
    run_to(ELEV_DOOR_OPEN);
    run(DOOR_HOLD_TICKS - 1);
    CHECK_EQ(elevator_open_door(), RESULT_OK);      /* restarts the hold time */
    CHECK_EQ(run_to(ELEV_DOOR_CLOSING), DOOR_HOLD_TICKS);
    run_to(ELEV_IDLE);
    elevator_open_door();
    run_to(ELEV_DOOR_OPEN);
    CHECK_EQ(elevator_close_door(), RESULT_OK);
    CHECK_EQ(e->state, ELEV_DOOR_CLOSING);          /* does not wait */
    run_to(ELEV_IDLE);
    elevator_request(1);
    run_to(ELEV_MOVING);
    CHECK_EQ(elevator_open_door(), RESULT_MOVING);
    CHECK_EQ(elevator_close_door(), RESULT_MOVING);
    CHECK_EQ(e->state, ELEV_MOVING);
}

static void emergency_while_moving(void)
{
    start();
    elevator_request(3);
    run(100);
    elevator_set_conditions(SOURCE_SWITCH, COND_EMERGENCY);
    uint32_t position = e->travel;
    run(3000);
    CHECK_EQ(e->travel, position);
    CHECK_EQ(e->floor, 0);
    CHECK(!elevator_in_motion(e));
    CHECK_EQ(elevator_request(1), RESULT_EMERGENCY);
    CHECK_EQ(elevator_open_door(), RESULT_EMERGENCY);
    CHECK_EQ(elevator_close_door(), RESULT_EMERGENCY);
    elevator_set_conditions(SOURCE_SWITCH, 0);
    CHECK(elevator_in_motion(e));
    CHECK_EQ(run_to(ELEV_DOOR_OPENING), 3 * TRAVEL_TICKS - position);
    CHECK_EQ(e->floor, 3);
}

static void emergency_while_closing(void)
{
    start();
    elevator_request(0);
    run_to(ELEV_DOOR_CLOSING);
    run(30);
    elevator_set_conditions(SOURCE_SWITCH, COND_EMERGENCY);
    run(500);
    CHECK_EQ(e->door, DOOR_MOVE_TICKS - 30);
    elevator_set_conditions(SOURCE_SWITCH, 0);
    CHECK_EQ(e->state, ELEV_DOOR_OPENING);
}

static void maintenance(void)
{
    start();
    elevator_request(3);
    elevator_request(2);
    run(50);
    elevator_set_conditions(SOURCE_SWITCH, COND_MAINTENANCE);
    CHECK_EQ(e->requests, 0);
    CHECK_EQ(count_events(EVENT_REQUESTS_CANCELLED, FLOOR_BIT(3) | FLOOR_BIT(2)), 1);
    run(1000);
    CHECK_EQ(e->state, ELEV_IDLE);
    CHECK_EQ(e->floor, 1);                          /* stopped at the next floor */
    CHECK_EQ(elevator_request(0), RESULT_MAINTENANCE);
    CHECK_EQ(elevator_open_door(), RESULT_OK);
    run(5000);
    CHECK_EQ(e->state, ELEV_DOOR_OPEN);             /* stays open */
    CHECK_EQ(elevator_close_door(), RESULT_OK);
    run(500);
    CHECK_EQ(e->state, ELEV_IDLE);
    elevator_set_conditions(SOURCE_SWITCH, 0);
    CHECK_EQ(elevator_request(0), RESULT_OK);
}

static void two_sources(void)
{
    start();
    elevator_set_conditions(SOURCE_SWITCH, COND_OVERLOAD);
    elevator_set_conditions(SOURCE_UART, COND_OVERLOAD);
    elevator_set_conditions(SOURCE_SWITCH, 0);
    CHECK_EQ(e->conditions, COND_OVERLOAD);
    elevator_set_conditions(SOURCE_UART, 0);
    CHECK_EQ(e->conditions, 0);
    CHECK_EQ(count_events(EVENT_COND_ON, COND_OVERLOAD), 1);
    CHECK_EQ(count_events(EVENT_COND_OFF, COND_OVERLOAD), 1);
    CHECK_EQ(e->stats.cond_count[0], 1);
}

static void statistics(void)
{
    const uint32_t stop = DOOR_MOVE_TICKS + DOOR_HOLD_TICKS + DOOR_MOVE_TICKS + 1;
    const uint32_t wait2 = TRAVEL_TICKS + 1;
    const uint32_t wait3 = wait2 + stop + TRAVEL_TICKS;
    const uint32_t wait4 = wait3 + stop + TRAVEL_TICKS;

    start();
    elevator_request(3);
    elevator_request(1);
    elevator_request(2);
    run(5000);
    CHECK(strcmp(arrivals(), "2 3 4") == 0);
    CHECK_EQ(e->stats.requests, 3);
    CHECK_EQ(e->stats.served, 3);
    CHECK_EQ(e->stats.floors_travelled, 3);
    CHECK_EQ(e->stats.fcfs_floors, 6);
    CHECK_EQ(e->stats.door_cycles, 3);
    CHECK_EQ(e->stats.wait_max, wait4);
    CHECK_EQ(e->stats.wait_total, wait2 + wait3 + wait4);
}

/* CLOSE in the same tick as OPEN: the door has not started to move yet. */
static void close_right_after_open(void)
{
    start();
    elevator_open_door();
    elevator_close_door();
    run(2);
    CHECK_EQ(e->state, ELEV_IDLE);
    CHECK_EQ(e->door, 0);
}

/* Random operation; the safety rules must hold at every tick. */
static void random_operation(void)
{
    uint32_t cancelled = 0;

    start();
    srand(1);
    for (unsigned t = 0; t < 1000000u && test_failures == 0; t++) {
        elevator_t before = *e;

        if (rand() % 150 == 0) (void)elevator_request((uint32_t)rand() % FLOOR_COUNT);
        if (rand() % 900 == 0) (void)elevator_open_door();
        if (rand() % 900 == 0) (void)elevator_close_door();
        if (rand() % 700 == 0) {
            /* mostly no condition, otherwise a random combination */
            uint32_t pending = e->requests;
            uint32_t cond = (rand() % 3 != 0) ? 0u : (uint32_t)rand() % 16u;

            elevator_set_conditions(SOURCE_SWITCH, cond);
            cancelled += (uint32_t)__builtin_popcount(pending & ~e->requests);
        }
        elevator_tick();

        CHECK(e->floor < FLOOR_COUNT);
        CHECK(e->door <= DOOR_MOVE_TICKS);
        if (e->state == ELEV_MOVING) {
            CHECK_EQ(e->door, 0);                               /* door closed */
            CHECK(e->direction != DIR_NONE);
        }
        if ((e->conditions & COND_EMERGENCY) != 0) {
            CHECK_EQ(e->travel, before.travel);                 /* nothing moves */
            CHECK_EQ(e->door, before.door);
        }
        if ((e->conditions & COND_OVERLOAD) != 0) {             /* no departure */
            CHECK(!(before.state != ELEV_MOVING && e->state == ELEV_MOVING));
        }
        if ((e->conditions & (COND_OVERLOAD | COND_OBSTACLE)) != 0) {
            CHECK(e->door >= before.door);                      /* no closing */
        }
        CHECK_EQ(e->stats.requests, e->stats.served + cancelled +
                                    (uint32_t)__builtin_popcount(e->requests));
    }
    elevator_set_conditions(SOURCE_SWITCH, 0);
    run(20000);
    CHECK_EQ(e->state, ELEV_IDLE);
    CHECK_EQ(e->requests, 0);                                   /* nobody forgotten */
    CHECK(e->stats.served > 1000);
    CHECK(cancelled > 10);
}

const test_case_t ELEVATOR_TESTS[] = {
    { "ELV-01", "Initial state: floor 1, idle, door closed",            initial_state },
    { "ELV-02", "One trip: travel, door and hold times",                single_trip_timing },
    { "ELV-03", "Request at the current floor only opens the door",     request_current_floor },
    { "ELV-04", "Invalid floor and duplicate request",                  invalid_and_duplicate },
    { "ELV-05", "New request on the way is served first",               pick_up_on_the_way },
    { "ELV-06", "Request behind the cabin waits for the turn",          request_behind_waits },
    { "ELV-07", "Overload keeps the door open",                         overload_keeps_door_open },
    { "ELV-08", "Overload before departure opens the door",             overload_before_departure },
    { "ELV-09", "Overload while moving: stop at the target, then hold", overload_while_moving },
    { "ELV-10", "Obstacle reopens a closing door",                      obstacle_reopens_door },
    { "ELV-11", "Call at the current floor reopens a closing door",     request_reopens_door },
    { "ELV-12", "OPEN and CLOSE commands",                              manual_door },
    { "ELV-13", "Emergency stop while moving, then resume",             emergency_while_moving },
    { "ELV-14", "Emergency stop while closing, door reopens",           emergency_while_closing },
    { "ELV-15", "Maintenance mode",                                     maintenance },
    { "ELV-16", "Condition from switch and UART at the same time",      two_sources },
    { "ELV-17", "Statistics: LOOK 3 floors, FCFS 6 floors",             statistics },
    { "ELV-18", "1,000,000 ticks of random operation, safety rules",    random_operation },
    { "ELV-19", "CLOSE in the same tick as OPEN",                       close_right_after_open },
    { NULL, NULL, NULL }
};
