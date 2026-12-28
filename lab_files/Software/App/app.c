#include "app.h"
#include <stdint.h>
#include "board.h"
#include "commands.h"
#include "config.h"
#include "display.h"
#include "elevator.h"
#include "gpio.h"
#include "inputs.h"
#include "leds.h"
#include "oled.h"
#include "report.h"
#include "timer.h"
#include "uart.h"

static void handle_inputs(void)
{
    uint32_t state = inputs_state();
    uint32_t pressed = inputs_pressed();
    uint32_t calls = ((pressed & IN_CALL_MASK) >> IN_CALL_SHIFT) |
                     ((pressed & IN_CABIN_MASK) >> IN_CABIN_SHIFT);
    uint32_t cond = 0u;
    uint32_t f;

    if ((state & IN_OVERLOAD) != 0u) {
        cond |= COND_OVERLOAD;
    }
    if ((state & IN_OBSTACLE) != 0u) {
        cond |= COND_OBSTACLE;
    }
    if ((state & IN_MAINTENANCE) != 0u) {
        cond |= COND_MAINTENANCE;
    }
    if ((state & IN_EMERGENCY) != 0u) {
        cond |= COND_EMERGENCY;
    }
    elevator_set_conditions(SOURCE_SWITCH, cond);

    for (f = 0u; f < FLOOR_COUNT; f++) {
        if ((calls & FLOOR_BIT(f)) != 0u) {
            (void)elevator_request(f);
        }
    }
    if ((pressed & IN_OPEN_DOOR) != 0u) {
        (void)elevator_open_door();
    }
}

static void update_leds(const elevator_t *e)
{
    uint32_t leds = FLOOR_BIT(e->floor) << OUT_FLOOR_SHIFT;

    if (elevator_in_motion(e)) {
        leds |= (e->direction == DIR_UP) ? OUT_MOVING_UP : OUT_MOVING_DOWN;
    }
    if (e->door != 0u) {
        leds |= OUT_DOOR_OPEN;
    }
    if (e->conditions != 0u && (e->time / BLINK_TICKS) % 2u == 0u) {
        leds |= OUT_WARNING;
    }
    leds_set(leds);
}

void app_init(void)
{
    gpio_init();
    uart_init();
    oled_init();
    inputs_init();
    elevator_init(report_event);
    commands_init();
    timer_init(TICK_MS);
}

void app_tick(void)
{
    const elevator_t *e = elevator_get();

    inputs_scan();
    handle_inputs();
    elevator_tick();
    update_leds(e);
    if (e->time % DISPLAY_TICKS == 0u) {
        display_update(e);
    }
}

void app_background(void)
{
    commands_poll();
}
