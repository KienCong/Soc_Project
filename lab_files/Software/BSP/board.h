/*
 * ZedBoard pin mapping on the GPIO peripheral.
 *
 * Bits 0-4 of the input port are wired in the current AHBLITE_SYS.v (SW0-SW4)
 * and bits 0-3 of the output port (LED0-LED3). The other bits are the mapping
 * required by the project; until the RTL connects them they read as 0 and the
 * UART console commands (GOTO, OPEN, OBSTACLE, MAINT, ESTOP) replace them.
 *
 * RTL connection expected by this file:
 *   .GPIOIN ({3'b000, BTNC, BTND, BTNR, BTNU, BTNL, sw[7:0]})
 *   .GPIOOUT(LED[7:0])
 */
#ifndef BOARD_H
#define BOARD_H

/* Inputs */
#define IN_CALL_SHIFT       0u              /* SW0-SW3: call at floor 1-4 */
#define IN_CALL_MASK        (0xFu << IN_CALL_SHIFT)
#define IN_OVERLOAD         (1u << 4)       /* SW4 */
#define IN_OBSTACLE         (1u << 5)       /* SW5 */
#define IN_MAINTENANCE      (1u << 6)       /* SW6 */
#define IN_EMERGENCY        (1u << 7)       /* SW7 */
#define IN_CABIN_SHIFT      8u              /* BTNL,BTNU,BTNR,BTND: go to floor 1-4 */
#define IN_CABIN_MASK       (0xFu << IN_CABIN_SHIFT)
#define IN_OPEN_DOOR        (1u << 12)      /* BTNC */
#define IN_COUNT            13u

/* Inputs that raise IRQ3 when they change (see sw_irq in AHBLITE_SYS.v) */
#define IN_IRQ_MASK         IN_CALL_MASK

/* Outputs */
#define OUT_FLOOR_SHIFT     0u              /* LED0-LED3: current floor */
#define OUT_MOVING_UP       (1u << 4)       /* LED4 */
#define OUT_MOVING_DOWN     (1u << 5)       /* LED5 */
#define OUT_DOOR_OPEN       (1u << 6)       /* LED6 */
#define OUT_WARNING         (1u << 7)       /* LED7 */

#endif
