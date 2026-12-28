/* UART commands. Type HELP on the terminal for the list. */
#ifndef COMMANDS_H
#define COMMANDS_H

void commands_init(void);       /* banner and first prompt */
void commands_poll(void);       /* execute at most one received command */

#endif
