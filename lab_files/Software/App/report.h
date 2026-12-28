/* Reports printed on the console: status panel, statistics and event log */
#ifndef REPORT_H
#define REPORT_H

#include <stdint.h>
#include "elevator.h"

void report_status(void);
void report_statistics(void);
void report_event(event_t event, uint32_t arg);     /* event_handler_t */

#endif
