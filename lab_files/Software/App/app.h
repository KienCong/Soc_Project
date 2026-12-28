/* Application: connects the board inputs/outputs to the elevator controller */
#ifndef APP_H
#define APP_H

void app_init(void);
void app_tick(void);            /* call every TICK_MS */
void app_background(void);      /* call from the main loop */

#endif
