#include "elevator.h"
#include "config.h"

static elevator_t elev;
static event_handler_t on_event;
static uint32_t cond_source[SOURCE_COUNT];
static uint32_t request_time[FLOOR_COUNT];
static uint32_t door_hold;              /* ticks the door has been open */

/* First-come first-served reference, to compare with LOOK in the statistics */
static uint32_t fcfs_floor;
static uint32_t fcfs_completed;         /* value when the request list was last empty */

static bool active(uint32_t conditions)
{
    return (elev.conditions & conditions) != 0u;
}

static bool requested(uint32_t floor)
{
    return (elev.requests & FLOOR_BIT(floor)) != 0u;
}

static uint32_t distance(uint32_t a, uint32_t b)
{
    return (a > b) ? a - b : b - a;
}

static void update_target(void)
{
    direction_t dir = elev.direction;

    if (elev.state != ELEV_MOVING) {
        dir = scheduler_direction(elev.floor, dir, elev.requests);
    }
    elev.target = scheduler_next_stop(elev.floor, dir, elev.requests);
}

/* The cabin is at the requested floor: remove the request from the list. */
static void serve_current_floor(void)
{
    uint32_t wait;

    if (!requested(elev.floor)) {
        return;
    }
    elev.requests &= ~FLOOR_BIT(elev.floor);

    wait = elev.time - request_time[elev.floor];
    elev.stats.served++;
    elev.stats.wait_total += wait;
    if (wait > elev.stats.wait_max) {
        elev.stats.wait_max = wait;
    }
    if (elev.requests == 0u) {
        fcfs_completed = elev.stats.fcfs_floors;
    }
}

static void open_door(void)
{
    elev.state = ELEV_DOOR_OPENING;
}

static void depart(void)
{
    elev.direction = scheduler_direction(elev.floor, elev.direction, elev.requests);
    elev.state = ELEV_MOVING;
    elev.travel = 0u;
    update_target();
    on_event(EVENT_DEPART, elev.target);
}

/* ---- One function per state, called every tick ---- */

static void tick_idle(void)
{
    if (elev.requests == 0u) {
        elev.direction = DIR_NONE;
    } else if (requested(elev.floor) || active(COND_OVERLOAD)) {
        /* Overloaded with requests waiting: open so that people can get out. */
        open_door();
    } else {
        depart();
    }
}

static void tick_moving(void)
{
    if (++elev.travel < TRAVEL_TICKS) {
        return;
    }

    elev.travel = 0u;
    if (elev.direction == DIR_UP) {
        elev.floor++;
    } else {
        elev.floor--;
    }
    elev.stats.floors_travelled++;

    if (requested(elev.floor)) {
        on_event(EVENT_ARRIVE, elev.floor);
        serve_current_floor();
        open_door();
    } else if (elev.requests == 0u) {
        /* Requests were cancelled on the way: stop at the first floor. */
        on_event(EVENT_ARRIVE, elev.floor);
        elev.state = ELEV_IDLE;
    } else {
        on_event(EVENT_PASS, elev.floor);
        elev.direction = scheduler_direction(elev.floor, elev.direction, elev.requests);
    }
}

static void tick_door_opening(void)
{
    serve_current_floor();
    if (++elev.door >= DOOR_MOVE_TICKS) {
        elev.door = DOOR_MOVE_TICKS;
        elev.state = ELEV_DOOR_OPEN;
        elev.stats.door_cycles++;
        door_hold = 0u;
        on_event(EVENT_DOOR_OPEN, elev.floor);
    }
}

static void tick_door_open(void)
{
    if (requested(elev.floor) || active(COND_OVERLOAD | COND_OBSTACLE | COND_MAINTENANCE)) {
        serve_current_floor();
        door_hold = 0u;
    } else if (++door_hold >= DOOR_HOLD_TICKS) {
        elev.state = ELEV_DOOR_CLOSING;
    }
}

static void tick_door_closing(void)
{
    if (requested(elev.floor) || active(COND_OVERLOAD | COND_OBSTACLE)) {
        open_door();
        return;
    }
    /* Already 0 if CLOSE arrives before the door has started to open. */
    if (elev.door != 0u) {
        elev.door--;
    }
    if (elev.door == 0u) {
        elev.state = ELEV_IDLE;
        on_event(EVENT_DOOR_CLOSED, elev.floor);
    }
}

/* ---- Public functions ---- */

void elevator_init(event_handler_t handler)
{
    on_event = handler;
    elev.target = FLOOR_NONE;
}

void elevator_tick(void)
{
    elev.time++;

    /* Emergency stop freezes the cabin and the door. The state is kept, so the
     * elevator continues from the same point after the release. */
    if (active(COND_EMERGENCY)) {
        return;
    }

    switch (elev.state) {
    case ELEV_IDLE:         tick_idle();         break;
    case ELEV_MOVING:       tick_moving();       break;
    case ELEV_DOOR_OPENING: tick_door_opening(); break;
    case ELEV_DOOR_OPEN:    tick_door_open();    break;
    case ELEV_DOOR_CLOSING: tick_door_closing(); break;
    default:                                     break;
    }
    update_target();
}

result_t elevator_request(uint32_t floor)
{
    if (floor >= FLOOR_COUNT) {
        return RESULT_INVALID_FLOOR;
    }
    if (active(COND_EMERGENCY)) {
        return RESULT_EMERGENCY;
    }
    if (active(COND_MAINTENANCE)) {
        return RESULT_MAINTENANCE;
    }
    if (requested(floor)) {
        return RESULT_ALREADY_SET;
    }

    elev.requests |= FLOOR_BIT(floor);
    request_time[floor] = elev.time;
    elev.stats.requests++;
    elev.stats.fcfs_floors += distance(fcfs_floor, floor);
    fcfs_floor = floor;
    update_target();
    on_event(EVENT_REQUEST, floor);
    return RESULT_OK;
}

result_t elevator_open_door(void)
{
    if (active(COND_EMERGENCY)) {
        return RESULT_EMERGENCY;
    }
    if (elev.state == ELEV_MOVING) {
        return RESULT_MOVING;
    }
    if (elev.state == ELEV_DOOR_OPEN) {
        door_hold = 0u;
    } else {
        open_door();
    }
    return RESULT_OK;
}

result_t elevator_close_door(void)
{
    if (active(COND_EMERGENCY)) {
        return RESULT_EMERGENCY;
    }
    if (elev.state == ELEV_MOVING) {
        return RESULT_MOVING;
    }
    if (active(COND_OVERLOAD | COND_OBSTACLE)) {
        return RESULT_DOOR_BLOCKED;
    }
    if (elev.state == ELEV_DOOR_OPEN || elev.state == ELEV_DOOR_OPENING) {
        elev.state = ELEV_DOOR_CLOSING;
    }
    return RESULT_OK;
}

void elevator_set_conditions(cond_source_t source, uint32_t conditions)
{
    uint32_t now;
    uint32_t changed;
    uint32_t i;

    cond_source[source] = conditions;
    now = cond_source[SOURCE_SWITCH] | cond_source[SOURCE_UART];
    changed = now ^ elev.conditions;
    if (changed == 0u) {
        return;
    }
    elev.conditions = now;

    for (i = 0u; i < COND_COUNT; i++) {
        uint32_t bit = 1u << i;

        if ((changed & bit) == 0u) {
            continue;
        }
        if ((now & bit) != 0u) {
            elev.stats.cond_count[i]++;
            on_event(EVENT_COND_ON, bit);
        } else {
            on_event(EVENT_COND_OFF, bit);
        }
    }

    if ((changed & now & COND_MAINTENANCE) != 0u && elev.requests != 0u) {
        uint32_t cancelled = elev.requests;

        elev.requests = 0u;
        elev.stats.fcfs_floors = fcfs_completed;    /* never travelled */
        fcfs_floor = elev.floor;
        update_target();
        on_event(EVENT_REQUESTS_CANCELLED, cancelled);
    }

    /* After an emergency stop a half closed door opens again. */
    if ((changed & ~now & COND_EMERGENCY) != 0u && elev.state == ELEV_DOOR_CLOSING) {
        open_door();
    }
}

uint32_t elevator_get_conditions(cond_source_t source)
{
    return cond_source[source];
}

const elevator_t *elevator_get(void)
{
    return &elev;
}

bool elevator_in_motion(const elevator_t *e)
{
    return e->state == ELEV_MOVING && (e->conditions & COND_EMERGENCY) == 0u;
}
