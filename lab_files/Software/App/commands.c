#include "commands.h"
#include <stddef.h>
#include <stdint.h>
#include "console.h"
#include "elevator.h"
#include "report.h"
#include "uart.h"

/* Free transmit buffer needed before a command is executed, so that the
 * longest reply (HELP) is never cut. */
#define REPLY_SPACE     720u

typedef struct {
    const char *name;
    void (*run)(const char *arg, uint32_t cond);
    uint32_t cond;              /* COND_x for the ON/OFF commands */
} command_t;

static char to_upper(char c)
{
    return (c >= 'a' && c <= 'z') ? (char)(c - 'a' + 'A') : c;
}

static bool equal(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

static void put_result(result_t result)
{
    static const char *const TEXT[] = {
        [RESULT_OK]            = "OK\r\n",
        [RESULT_ALREADY_SET]   = "Already requested\r\n",
        [RESULT_INVALID_FLOOR] = "Error: floor must be 1-4\r\n",
        [RESULT_MOVING]        = "Rejected: elevator is moving\r\n",
        [RESULT_DOOR_BLOCKED]  = "Rejected: overload or obstacle\r\n",
        [RESULT_MAINTENANCE]   = "Rejected: maintenance mode\r\n",
        [RESULT_EMERGENCY]     = "Rejected: emergency stop\r\n"
    };

    console_clear_line();
    console_puts(TEXT[result]);
}

static void cmd_call(const char *arg, uint32_t cond)
{
    uint32_t floor = FLOOR_NONE;

    (void)cond;
    if (arg[0] >= '1' && arg[0] <= '9' && arg[1] == '\0') {
        floor = (uint32_t)(arg[0] - '1');
    }
    put_result(elevator_request(floor));
}

static void cmd_open(const char *arg, uint32_t cond)
{
    (void)arg;
    (void)cond;
    put_result(elevator_open_door());
}

static void cmd_close(const char *arg, uint32_t cond)
{
    (void)arg;
    (void)cond;
    put_result(elevator_close_door());
}

static void cmd_status(const char *arg, uint32_t cond)
{
    (void)arg;
    (void)cond;
    report_status();
}

static void cmd_stats(const char *arg, uint32_t cond)
{
    (void)arg;
    (void)cond;
    report_statistics();
}

static void cmd_condition(const char *arg, uint32_t cond)
{
    uint32_t active = elevator_get_conditions(SOURCE_UART);

    if (equal(arg, "ON")) {
        active |= cond;
    } else if (equal(arg, "OFF")) {
        active &= ~cond;
    } else {
        console_puts("Error: use ON or OFF\r\n");
        return;
    }
    elevator_set_conditions(SOURCE_UART, active);

    if (((elevator_get()->conditions & ~active) & cond) != 0u) {
        console_clear_line();
        console_puts("Still active: board switch is on\r\n");
    } else {
        put_result(RESULT_OK);
    }
}

static void cmd_help(const char *arg, uint32_t cond)
{
    (void)arg;
    (void)cond;
    console_puts(
        "CALL n           call the elevator to floor n (1-4)\r\n"
        "GOTO n           select floor n inside the cabin\r\n"
        "OPEN, CLOSE      open or close the door\r\n"
        "STATUS           show the current state\r\n"
        "STATS            show statistics\r\n"
        "OVERLOAD ON|OFF  simulate an overloaded cabin\r\n"
        "OBSTACLE ON|OFF  simulate an obstacle in the door\r\n"
        "MAINT ON|OFF     maintenance mode\r\n"
        "ESTOP ON|OFF     emergency stop\r\n"
        "HELP             show this list\r\n");
}

static const command_t COMMANDS[] = {
    { "CALL",     cmd_call,      0u },
    { "GOTO",     cmd_call,      0u },
    { "OPEN",     cmd_open,      0u },
    { "CLOSE",    cmd_close,     0u },
    { "STATUS",   cmd_status,    0u },
    { "STATS",    cmd_stats,     0u },
    { "OVERLOAD", cmd_condition, COND_OVERLOAD },
    { "OBSTACLE", cmd_condition, COND_OBSTACLE },
    { "MAINT",    cmd_condition, COND_MAINTENANCE },
    { "ESTOP",    cmd_condition, COND_EMERGENCY },
    { "HELP",     cmd_help,      0u }
};

/* Split "  call   3 " into "CALL" and "3". */
static char *next_word(char **cursor)
{
    char *p = *cursor;
    char *word;

    while (*p == ' ') {
        p++;
    }
    word = p;
    while (*p != '\0' && *p != ' ') {
        *p = to_upper(*p);
        p++;
    }
    if (*p != '\0') {
        *p++ = '\0';
    }
    *cursor = p;
    return word;
}

static void execute(char *line)
{
    const char *name = next_word(&line);
    const char *arg = next_word(&line);
    uint32_t i;

    for (i = 0u; i < sizeof COMMANDS / sizeof COMMANDS[0]; i++) {
        if (equal(name, COMMANDS[i].name)) {
            COMMANDS[i].run(arg, COMMANDS[i].cond);
            return;
        }
    }
    if (*name != '\0') {
        console_puts("Unknown command, type HELP\r\n");
    }
}

void commands_init(void)
{
    console_puts("\r\n");
    report_status();
    console_puts("Type HELP for the command list\r\n");
    console_prompt();
}

void commands_poll(void)
{
    char *line;

    if (uart_tx_free() < REPLY_SPACE) {
        return;         /* received characters stay in the RX buffer */
    }
    line = console_read_line();
    if (line != NULL) {
        execute(line);
        console_prompt();
    }
}
