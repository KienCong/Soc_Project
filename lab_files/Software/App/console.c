#include "console.h"
#include <stddef.h>
#include "config.h"
#include "uart.h"

#define LINE_SIZE   32u

static char line[LINE_SIZE + 1u];
static uint32_t length;

void console_puts(const char *s)
{
    while (*s != '\0') {
        uart_put_char(*s++);
    }
}

void console_putu(uint32_t value)
{
    char digits[11];
    uint32_t i = sizeof digits - 1u;

    digits[i] = '\0';
    do {
        digits[--i] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value != 0u);
    console_puts(&digits[i]);
}

void console_put_seconds(uint32_t ticks)
{
    uint32_t hundredths = ticks % (1000u / TICK_MS);

    console_putu(ticks / (1000u / TICK_MS));
    uart_put_char('.');
    if (hundredths < 10u) {
        uart_put_char('0');
    }
    console_putu(hundredths);
}

void console_prompt(void)
{
    uint32_t i;

    console_puts("> ");
    for (i = 0u; i < length; i++) {
        uart_put_char(line[i]);
    }
}

void console_clear_line(void)
{
    console_puts("\r\x1B[K");
}

char *console_read_line(void)
{
    char c;

    while (uart_get_char(&c)) {
        if (c == '\r' || c == '\n') {
            if (length != 0u) {
                line[length] = '\0';
                length = 0u;
                console_puts("\r\n");
                return line;
            }
        } else if (c == '\b' || c == 0x7F) {
            if (length != 0u) {
                length--;
                console_puts("\b \b");
            }
        } else if (c >= ' ' && c <= '~' && length < LINE_SIZE) {
            line[length++] = c;
            uart_put_char(c);
        }
    }
    return NULL;
}
