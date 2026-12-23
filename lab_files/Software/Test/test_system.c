/* System tests: the complete firmware (drivers, interrupts, main loop) on the
 * register-level simulator. Input: switches, buttons, UART. Output: LEDs, UART,
 * OLED. */
#include <stddef.h>
#include <string.h>
#include "board.h"
#include "elevator.h"
#include "soc_sim.h"
#include "test.h"

#define SW(n)       (1u << (n))
#define BTNL        (1u << (IN_CABIN_SHIFT + 0u))
#define BTNU        (1u << (IN_CABIN_SHIFT + 1u))
#define BTNR        (1u << (IN_CABIN_SHIFT + 2u))
#define BTND        (1u << (IN_CABIN_SHIFT + 3u))
#define BTNC        IN_OPEN_DOOR
#define LED(n)      (1u << (n))

#define CHECK_UART(text)        CHECK(strstr(sim_uart_output(), text) != NULL)
#define CHECK_NOT_UART(text)    CHECK(strstr(sim_uart_output(), text) == NULL)
#define CHECK_OLED(page, text)  CHECK(strstr(sim_oled_text(page), text) != NULL)

/* Start the complete board and discard the start-up messages. */
static void boot(void)
{
    sim_start(WIRING_FULL_IN, WIRING_FULL_OUT, 0u);
    sim_run_ms(500);
    sim_uart_clear();
}

static void press(uint32_t button)
{
    sim_set_inputs(button);
    sim_run_ms(100);
    sim_set_inputs(0u);
    sim_run_ms(100);
}

static void command(const char *line)
{
    sim_uart_clear();
    sim_uart_send(line);
    sim_uart_send("\r");
    sim_run_ms(500);
}

static unsigned count_text(const char *text)
{
    unsigned n = 0;

    for (const char *p = sim_uart_output(); (p = strstr(p, text)) != NULL; p++) {
        n++;
    }
    return n;
}

static void start_up(void)
{
    sim_start(WIRING_FULL_IN, WIRING_FULL_OUT, SW(2));      /* SW2 already on */
    sim_run_ms(500);
    CHECK_UART("SMART ELEVATOR SYSTEM");
    CHECK_UART("Current Floor : 1\r\n");
    CHECK_UART("Type HELP");
    CHECK_EQ(sim_leds(), LED(0));
    CHECK_EQ(elevator_get()->stats.requests, 0);            /* not a new call */
    CHECK_OLED(0, "FLOOR 01");
    CHECK_OLED(3, "READY");
}

static void call_switches(void)
{
    static const char *const LOG[] = {
        "Request floor 1", "Request floor 2", "Request floor 3", "Request floor 4"
    };

    boot();
    for (unsigned i = 0; i < 4; i++) {
        uint32_t others = SW(i) - 1u;

        /* contact bounce: on, off, on */
        sim_set_inputs(others | SW(i));
        sim_run_ms(4);
        sim_set_inputs(others);
        sim_run_ms(4);
        sim_set_inputs(others | SW(i));
        sim_run_ms(200);
        CHECK_EQ(count_text(LOG[i]), 1);
    }
    sim_set_inputs(0u);                                     /* off is not a call */
    sim_run_ms(300);
    CHECK_EQ(elevator_get()->stats.requests, 4);
}

static void short_pulse(void)
{
    boot();
    for (unsigned i = 0; i < 13; i++) {
        sim_set_inputs(1u << i);
        sim_run_ms(12);
        sim_set_inputs(0u);
        sim_run_ms(200);
    }
    CHECK_EQ(elevator_get()->stats.requests, 0);
    CHECK_EQ(elevator_get()->conditions, 0);
    CHECK_EQ(sim_leds(), LED(0));
    CHECK_EQ(strlen(sim_uart_output()), 0);
}

static void cabin_buttons(void)
{
    static const uint32_t BUTTON[] = { BTNL, BTNU, BTNR, BTND };

    boot();
    for (unsigned i = 4; i-- > 0;) {
        press(BUTTON[i]);
        sim_run_ms(15000);
        CHECK_EQ(sim_leds(), LED(i));
        CHECK_EQ(elevator_get()->stats.served, 4 - i);
    }
}

static void open_button(void)
{
    boot();
    press(BTNC);
    sim_run_ms(1000);
    CHECK_EQ(elevator_get()->state, ELEV_DOOR_OPEN);
    CHECK_EQ(sim_leds(), LED(0) | LED(6));
}

static void assignment_example(void)
{
    const char *a, *b, *c;

    boot();
    sim_set_inputs(SW(3));
    sim_run_ms(200);
    sim_set_inputs(SW(3) | SW(1));
    sim_run_ms(200);
    sim_set_inputs(SW(3) | SW(1) | SW(2));
    sim_run_ms(25000);
    a = strstr(sim_uart_output(), "Arrived at floor 2");
    b = strstr(sim_uart_output(), "Arrived at floor 3");
    c = strstr(sim_uart_output(), "Arrived at floor 4");
    CHECK(a != NULL && b != NULL && c != NULL && a < b && b < c);
    command("STATS");
    CHECK_UART("Served           : 3\r\n");
    CHECK_UART("Floors (LOOK)    : 3\r\n");
    CHECK_UART("Floors (FCFS est): 6\r\n");
}

static void led_status(void)
{
    boot();
    press(BTNU);
    CHECK_EQ(sim_leds(), LED(0) | LED(4));                  /* up */
    sim_run_ms(2500);
    CHECK_EQ(sim_leds(), LED(1) | LED(6));                  /* floor 2, door open */
    sim_run_ms(6000);
    CHECK_EQ(sim_leds(), LED(1));
    press(BTNL);
    CHECK_EQ(sim_leds(), LED(1) | LED(5));                  /* down */
}

static void overload_switch(void)
{
    unsigned on = 0;

    boot();
    sim_set_inputs(SW(4) | SW(2));
    sim_run_ms(8000);
    CHECK_UART("OVERLOAD ON");
    CHECK_EQ(elevator_get()->floor, 0);
    CHECK_EQ(elevator_get()->state, ELEV_DOOR_OPEN);
    CHECK_OLED(0, "!! WARNING !!");
    CHECK_OLED(1, "OVERLOAD");
    CHECK_OLED(3, "PLEASE WAIT");
    for (unsigned i = 0; i < 20; i++) {                     /* LED7 blinks at 2 Hz */
        sim_run_ms(50);
        on += (sim_leds() & LED(7)) != 0;
    }
    CHECK(on >= 8 && on <= 12);
    sim_set_inputs(0u);
    sim_run_ms(10000);
    CHECK_UART("OVERLOAD OFF");
    CHECK_EQ(elevator_get()->floor, 2);
    CHECK_EQ(sim_leds() & LED(7), 0);
}

static void obstacle_switch(void)
{
    boot();
    press(BTNC);
    sim_run_ms(4200);
    CHECK_EQ(elevator_get()->state, ELEV_DOOR_CLOSING);
    sim_set_inputs(SW(5));
    sim_run_ms(100);
    CHECK_EQ(elevator_get()->state, ELEV_DOOR_OPENING);
    sim_run_ms(6000);
    CHECK_EQ(elevator_get()->state, ELEV_DOOR_OPEN);
    CHECK_OLED(1, "DOOR OBSTACLE");
    sim_set_inputs(0u);
    sim_run_ms(5000);
    CHECK_EQ(elevator_get()->state, ELEV_IDLE);
}

static void maintenance_switch(void)
{
    boot();
    sim_set_inputs(SW(6));
    sim_run_ms(500);
    CHECK_OLED(1, "MAINTENANCE");
    sim_set_inputs(SW(6) | SW(3));
    sim_run_ms(3000);
    CHECK_EQ(elevator_get()->stats.requests, 0);
    command("CALL 2");
    CHECK_UART("Rejected: maintenance mode");
}

static void emergency_switch(void)
{
    uint32_t position;

    boot();
    press(BTND);
    sim_run_ms(500);
    sim_set_inputs(SW(7));
    sim_run_ms(300);
    position = elevator_get()->travel;
    CHECK(position > 0);
    CHECK_EQ(sim_leds() & (LED(4) | LED(5)), 0);
    CHECK_OLED(1, "EMERGENCY STOP");
    sim_run_ms(5000);
    CHECK_EQ(elevator_get()->travel, position);
    command("CALL 2");
    CHECK_UART("Rejected: emergency stop");
    sim_set_inputs(0u);
    sim_run_ms(7000);
    CHECK_EQ(elevator_get()->floor, 3);
}

static void uart_requests(void)
{
    boot();
    command("CALL 3");
    CHECK_UART("Request floor 3");
    CHECK_UART("OK\r\n");
    command("CALL 3");
    CHECK_UART("Already requested");
    command("  goto   4 ");                                 /* case, spaces */
    CHECK_UART("Request floor 4");
    command("calk\b\x7Fll 2");                              /* both erase codes */
    CHECK_UART("Request floor 2");
    CHECK_EQ(elevator_get()->requests, FLOOR_BIT(1) | FLOOR_BIT(2) | FLOOR_BIT(3));
}

static void uart_door(void)
{
    boot();
    command("OPEN");
    CHECK_UART("OK\r\n");
    sim_run_ms(700);
    CHECK_EQ(elevator_get()->state, ELEV_DOOR_OPEN);
    command("CLOSE");
    CHECK_EQ(elevator_get()->state, ELEV_DOOR_CLOSING);
    sim_run_ms(1000);
    command("CALL 4");
    command("OPEN");
    CHECK_UART("Rejected: elevator is moving");
}

static void uart_errors(void)
{
    static const char *const BAD_FLOOR[] = { "CALL", "CALL 0", "CALL 5", "CALL 12", "CALL x" };

    boot();
    for (unsigned i = 0; i < 5; i++) {
        command(BAD_FLOOR[i]);
        CHECK_UART("Error: floor must be 1-4");
    }
    command("FLY 2");
    CHECK_UART("Unknown command");
    command("CALLS 2");
    CHECK_UART("Unknown command");
    command("MAINT maybe");
    CHECK_UART("Error: use ON or OFF");
    command("THIS LINE IS MUCH LONGER THAN THE LINE BUFFER 123");
    CHECK_UART("Unknown command");
    command("");
    CHECK_NOT_UART("Unknown");
    CHECK_EQ(elevator_get()->stats.requests, 0);
    CHECK_EQ(elevator_get()->conditions, 0);
}

static void uart_status(void)
{
    boot();
    command("CALL 3");
    command("CALL 4");
    sim_run_ms(1500);
    command("STATUS");
    CHECK_UART("===============================\r\n"
               "    SMART ELEVATOR SYSTEM\r\n"
               "===============================\r\n"
               "Current Floor : 2\r\n"
               "Direction     : UP\r\n"
               "Door          : CLOSED\r\n"
               "Target Floor  : 3\r\n"
               "Requests      : [3] [4] \r\n"
               "Overload      : NO\r\n");
    CHECK_UART("Emergency     : NO\r\n");
}

static void uart_conditions(void)
{
    static const struct { const char *on, *off, *line; uint32_t cond; } ITEM[] = {
        { "OVERLOAD ON", "OVERLOAD OFF", "Overload      : YES", COND_OVERLOAD },
        { "OBSTACLE ON", "OBSTACLE OFF", "Obstacle      : YES", COND_OBSTACLE },
        { "MAINT ON",    "MAINT OFF",    "Maintenance   : YES", COND_MAINTENANCE },
        { "ESTOP ON",    "ESTOP OFF",    "Emergency     : YES", COND_EMERGENCY }
    };

    boot();
    for (unsigned i = 0; i < 4; i++) {
        command(ITEM[i].on);
        CHECK_EQ(elevator_get()->conditions, ITEM[i].cond);
        command("STATUS");
        CHECK_UART(ITEM[i].line);
        CHECK_EQ(count_text("YES"), 1);
        command(ITEM[i].off);
        CHECK_EQ(elevator_get()->conditions, 0);
    }
    sim_set_inputs(SW(4));
    sim_run_ms(200);
    command("OVERLOAD OFF");
    CHECK_UART("Still active: board switch is on");
}

/* The simulator also fails if the UART FIFO is ever filled. */
static void uart_burst(void)
{
    boot();
    sim_uart_send("HELP\rSTATUS\rSTATS\rHELP\rCALL 2\r");
    sim_run_ms(4000);
    CHECK_EQ(count_text("CALL n           call the elevator"), 2);
    CHECK_EQ(count_text("HELP             show this list\r\n"), 2);
    CHECK_EQ(count_text("Emergency     : NO\r\n"), 1);
    CHECK_EQ(count_text("Emergency stops  : 0\r\n"), 1);
    CHECK_EQ(count_text("Request floor 2"), 1);
}

static void oled_screens(void)
{
    unsigned frames;

    boot();
    press(BTND);
    press(BTNR);
    sim_run_ms(200);
    CHECK_OLED(0, "UP");
    CHECK_OLED(0, "FLOOR 01");
    CHECK_OLED(3, "NEXT: 03 04");
    sim_run_ms(3900);
    CHECK_OLED(0, "FLOOR 03");
    CHECK_OLED(3, "DOOR OPENING");
    sim_run_ms(1000);
    CHECK_OLED(3, "DOOR OPEN");
    sim_run_ms(3000);
    CHECK_OLED(3, "DOOR CLOSING");
    frames = sim_oled_frames();
    sim_run_ms(1000);
    CHECK(sim_oled_frames() - frames >= 9 && sim_oled_frames() - frames <= 11);
}

/* RTL as delivered: only SW0-SW4 and LED0-LED3 are connected. */
static void current_wiring(void)
{
    sim_start(WIRING_CURRENT_IN, WIRING_CURRENT_OUT, 0u);
    sim_run_ms(500);
    sim_set_inputs(SW(5) | SW(6) | SW(7) | BTND | BTNC);
    sim_run_ms(1000);
    CHECK_EQ(elevator_get()->conditions, 0);
    CHECK_EQ(elevator_get()->state, ELEV_IDLE);
    sim_set_inputs(SW(1));
    sim_run_ms(9000);
    CHECK_EQ(sim_leds(), LED(1));
    command("GOTO 4");
    command("ESTOP ON");
    CHECK_EQ(elevator_get()->conditions, COND_EMERGENCY);
    command("ESTOP OFF");
    sim_run_ms(10000);
    CHECK_EQ(sim_leds(), LED(3));
}

const test_case_t SYSTEM_TESTS[] = {
    { "SYS-01", "Start-up: panel, LED, OLED; switch already on",        start_up },
    { "SYS-02", "SW0-SW3 call the elevator, contact bounce",            call_switches },
    { "SYS-03", "Pulses shorter than 30 ms are ignored",                short_pulse },
    { "SYS-04", "Assignment example 4,2,3 with switches and STATS",     assignment_example },
    { "SYS-05", "BTNL/U/R/D select floors 1-4",                         cabin_buttons },
    { "SYS-06", "BTNC opens the door",                                  open_button },
    { "SYS-07", "LED0-LED6: floor, direction, door",                    led_status },
    { "SYS-08", "SW4 overload, LED7 blinks",                            overload_switch },
    { "SYS-09", "SW5 obstacle",                                         obstacle_switch },
    { "SYS-10", "SW6 maintenance",                                      maintenance_switch },
    { "SYS-11", "SW7 emergency stop",                                   emergency_switch },
    { "SYS-12", "UART: CALL, GOTO, line editing",                       uart_requests },
    { "SYS-13", "UART: OPEN, CLOSE",                                    uart_door },
    { "SYS-14", "UART: wrong commands",                                 uart_errors },
    { "SYS-15", "UART: STATUS panel",                                   uart_status },
    { "SYS-16", "UART: OVERLOAD, OBSTACLE, MAINT, ESTOP",               uart_conditions },
    { "SYS-17", "UART: burst of commands, no lost characters",          uart_burst },
    { "SYS-18", "OLED screens and refresh rate",                        oled_screens },
    { "SYS-19", "Current RTL wiring: SW0-SW4, LED0-LED3 only",          current_wiring },
    { NULL, NULL, NULL }
};
