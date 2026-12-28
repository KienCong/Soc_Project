/* Text console on the UART: output helpers and command line input */
#ifndef CONSOLE_H
#define CONSOLE_H

#include <stdbool.h>
#include <stdint.h>

void console_puts(const char *s);
void console_putu(uint32_t value);
void console_put_seconds(uint32_t ticks);       /* "12.34" */

void console_prompt(void);                      /* prompt and text typed so far */
void console_clear_line(void);                  /* erase it before printing a message */

/* Handle received characters. Returns a complete line, or NULL. The line is
 * valid until the next call. */
char *console_read_line(void);

#endif
