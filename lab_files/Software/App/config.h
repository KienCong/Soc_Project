/* Elevator parameters */
#ifndef CONFIG_H
#define CONFIG_H

#define TICK_MS             10u
#define MS_TO_TICKS(ms)     ((ms) / TICK_MS)

#define FLOOR_COUNT         4u

#define TRAVEL_TICKS        MS_TO_TICKS(2000u)  /* one floor to the next */
#define DOOR_MOVE_TICKS     MS_TO_TICKS(1000u)  /* fully closed <-> fully open */
#define DOOR_HOLD_TICKS     MS_TO_TICKS(3000u)  /* time the door stays open */

#define DISPLAY_TICKS       MS_TO_TICKS(100u)   /* OLED refresh period */
#define BLINK_TICKS         MS_TO_TICKS(250u)   /* warning LED half period */

#endif
