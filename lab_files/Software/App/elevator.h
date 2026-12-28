/*
 * Elevator controller: request list, cabin movement, door and safety logic.
 * Knows nothing about switches, UART or OLED. Floors are numbered from 0.
 */
#ifndef ELEVATOR_H
#define ELEVATOR_H

#include <stdbool.h>
#include <stdint.h>
#include "scheduler.h"

typedef enum {
    ELEV_IDLE = 0,              /* at a floor, door closed */
    ELEV_MOVING,
    ELEV_DOOR_OPENING,
    ELEV_DOOR_OPEN,
    ELEV_DOOR_CLOSING
} elevator_state_t;

/* Conditions, used as a bit mask */
#define COND_OVERLOAD       (1u << 0)   /* the cabin must not leave */
#define COND_OBSTACLE       (1u << 1)   /* the door must not close */
#define COND_MAINTENANCE    (1u << 2)   /* no requests, door is operated manually */
#define COND_EMERGENCY      (1u << 3)   /* everything stops where it is */
#define COND_COUNT          4u

/* A condition is active while at least one source reports it */
typedef enum {
    SOURCE_SWITCH = 0,
    SOURCE_UART,
    SOURCE_COUNT
} cond_source_t;

typedef enum {
    RESULT_OK = 0,
    RESULT_ALREADY_SET,
    RESULT_INVALID_FLOOR,
    RESULT_MOVING,
    RESULT_DOOR_BLOCKED,        /* overload or obstacle */
    RESULT_MAINTENANCE,
    RESULT_EMERGENCY
} result_t;

typedef enum {
    EVENT_REQUEST = 0,          /* arg = floor */
    EVENT_DEPART,               /* arg = target floor */
    EVENT_PASS,                 /* arg = floor */
    EVENT_ARRIVE,               /* arg = floor */
    EVENT_DOOR_OPEN,            /* arg = floor */
    EVENT_DOOR_CLOSED,          /* arg = floor */
    EVENT_REQUESTS_CANCELLED,   /* arg = cancelled request mask */
    EVENT_COND_ON,              /* arg = COND_x */
    EVENT_COND_OFF              /* arg = COND_x */
} event_t;

typedef void (*event_handler_t)(event_t event, uint32_t arg);

typedef struct {
    uint32_t requests;          /* accepted requests */
    uint32_t served;            /* completed requests */
    uint32_t floors_travelled;
    uint32_t fcfs_floors;       /* same requests in first-come first-served order */
    uint32_t door_cycles;
    uint32_t wait_total;        /* ticks from request to arrival, all requests */
    uint32_t wait_max;          /* ticks */
    uint32_t cond_count[COND_COUNT];
} elevator_stats_t;

typedef struct {
    elevator_state_t state;
    direction_t direction;      /* DIR_NONE when there is nothing left to serve */
    uint32_t floor;             /* current floor, or the last one passed */
    uint32_t target;            /* next stop, or FLOOR_NONE */
    uint32_t requests;          /* pending floors */
    uint32_t conditions;        /* active COND_x */
    uint32_t travel;            /* 0..TRAVEL_TICKS, progress to the next floor */
    uint32_t door;              /* 0 = closed .. DOOR_MOVE_TICKS = open */
    uint32_t time;              /* ticks since start */
    elevator_stats_t stats;
} elevator_t;

void elevator_init(event_handler_t handler);
void elevator_tick(void);                       /* call every TICK_MS */

result_t elevator_request(uint32_t floor);
result_t elevator_open_door(void);
result_t elevator_close_door(void);
void elevator_set_conditions(cond_source_t source, uint32_t conditions);
uint32_t elevator_get_conditions(cond_source_t source);

const elevator_t *elevator_get(void);           /* read-only view */
bool elevator_in_motion(const elevator_t *e);   /* false during an emergency stop */

#endif
