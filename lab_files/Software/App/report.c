#include "report.h"
#include "config.h"
#include "console.h"

static const char RULER[] = "===============================\r\n";

static const char *const COND_NAME[COND_COUNT] = {
    "OVERLOAD", "DOOR OBSTACLE", "MAINTENANCE", "EMERGENCY STOP"
};

static void put_floor_list(uint32_t mask)
{
    uint32_t f;

    if (mask == 0u) {
        console_puts("-");
    }
    for (f = 0u; f < FLOOR_COUNT; f++) {
        if ((mask & FLOOR_BIT(f)) != 0u) {
            console_puts("[");
            console_putu(f + 1u);
            console_puts("] ");
        }
    }
}

static const char *direction_name(const elevator_t *e)
{
    if (!elevator_in_motion(e)) {
        return "STOPPED";
    }
    return (e->direction == DIR_UP) ? "UP" : "DOWN";
}

static const char *door_name(const elevator_t *e)
{
    switch (e->state) {
    case ELEV_DOOR_OPENING: return "OPENING";
    case ELEV_DOOR_OPEN:    return "OPEN";
    case ELEV_DOOR_CLOSING: return "CLOSING";
    default:                return "CLOSED";
    }
}

static void put_condition(const char *label, uint32_t conditions, uint32_t bit)
{
    console_puts(label);
    console_puts((conditions & bit) != 0u ? "YES\r\n" : "NO\r\n");
}

static void put_count(const char *label, uint32_t value)
{
    console_puts(label);
    console_putu(value);
    console_puts("\r\n");
}

void report_status(void)
{
    const elevator_t *e = elevator_get();

    console_puts(RULER);
    console_puts("    SMART ELEVATOR SYSTEM\r\n");
    console_puts(RULER);
    put_count("Current Floor : ", e->floor + 1u);
    console_puts("Direction     : ");
    console_puts(direction_name(e));
    console_puts("\r\nDoor          : ");
    console_puts(door_name(e));
    console_puts("\r\nTarget Floor  : ");
    if (e->target == FLOOR_NONE) {
        console_puts("-");
    } else {
        console_putu(e->target + 1u);
    }
    console_puts("\r\nRequests      : ");
    put_floor_list(e->requests);
    console_puts("\r\n");
    put_condition("Overload      : ", e->conditions, COND_OVERLOAD);
    put_condition("Obstacle      : ", e->conditions, COND_OBSTACLE);
    put_condition("Maintenance   : ", e->conditions, COND_MAINTENANCE);
    put_condition("Emergency     : ", e->conditions, COND_EMERGENCY);
    console_puts(RULER);
}

void report_statistics(void)
{
    const elevator_t *e = elevator_get();
    const elevator_stats_t *s = &e->stats;

    console_puts(RULER);
    console_puts("Uptime (s)       : ");
    console_put_seconds(e->time);
    put_count("\r\nRequests         : ", s->requests);
    put_count("Served           : ", s->served);
    put_count("Door cycles      : ", s->door_cycles);
    put_count("Floors (LOOK)    : ", s->floors_travelled);
    put_count("Floors (FCFS est): ", s->fcfs_floors);
    console_puts("Average wait (s) : ");
    console_put_seconds(s->served != 0u ? s->wait_total / s->served : 0u);
    console_puts("\r\nMaximum wait (s) : ");
    console_put_seconds(s->wait_max);
    put_count("\r\nOverloads        : ", s->cond_count[0]);
    put_count("Door obstacles   : ", s->cond_count[1]);
    put_count("Maintenance      : ", s->cond_count[2]);
    put_count("Emergency stops  : ", s->cond_count[3]);
    console_puts(RULER);
}

void report_event(event_t event, uint32_t arg)
{
    static const char *const FLOOR_EVENT[] = {
        [EVENT_REQUEST]     = "Request floor ",
        [EVENT_DEPART]      = "Moving to floor ",
        [EVENT_PASS]        = "Passing floor ",
        [EVENT_ARRIVE]      = "Arrived at floor ",
        [EVENT_DOOR_OPEN]   = "Door open at floor ",
        [EVENT_DOOR_CLOSED] = "Door closed at floor "
    };
    uint32_t i;

    console_clear_line();
    console_puts("[");
    console_put_seconds(elevator_get()->time);
    console_puts("] ");

    switch (event) {
    case EVENT_REQUESTS_CANCELLED:
        console_puts("Cancelled requests ");
        put_floor_list(arg);
        break;
    case EVENT_COND_ON:
    case EVENT_COND_OFF:
        for (i = 0u; i < COND_COUNT; i++) {
            if ((arg & (1u << i)) != 0u) {
                console_puts(COND_NAME[i]);
            }
        }
        console_puts(event == EVENT_COND_ON ? " ON" : " OFF");
        break;
    default:
        console_puts(FLOOR_EVENT[event]);
        console_putu(arg + 1u);
        break;
    }
    console_puts("\r\n");
    console_prompt();
}
