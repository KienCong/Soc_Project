/*
 * SoC description: memory map, registers and interrupts.
 * Must match AHBDCD.v, AHBLITE_SYS.v and the peripheral RTL.
 */
#ifndef SOC_H
#define SOC_H

#include <stdint.h>

#define SOC_HCLK_HZ         50000000u   /* 100 MHz oscillator / 2 */

/* ---- UART (AHBUART.v): fixed 19200 baud, 8N1, 16-byte FIFOs ---- */
typedef struct {
    volatile uint32_t DATA;             /* 0x00 W: push TX FIFO, R: pop RX FIFO */
    volatile uint32_t STATUS;           /* 0x04 R */
} uart_regs_t;

#define UART_STATUS_RX_EMPTY    (1u << 0)
#define UART_STATUS_TX_FULL     (1u << 1)

/* ---- Timer (AHBTIMER.v): 32-bit down counter ---- */
typedef struct {
    volatile uint32_t LOAD;             /* 0x00 */
    volatile uint32_t VALUE;            /* 0x04 */
    volatile uint32_t CTRL;             /* 0x08 */
    volatile uint32_t CLEAR;            /* 0x0C level sensitive: write 1, then 0 */
} timer_regs_t;

#define TIMER_CTRL_ENABLE       (1u << 0)
#define TIMER_CTRL_PERIODIC     (1u << 1)
#define TIMER_CTRL_PRESCALE16   (1u << 2)

/* ---- GPIO (AHBGPIO.v): LED outputs and switch inputs share DATA ---- */
typedef struct {
    volatile uint32_t DATA;             /* 0x00 */
    volatile uint32_t DIR;              /* 0x04 0: DATA reads inputs, 1: DATA writes outputs */
} gpio_regs_t;

#define GPIO_DIR_INPUT          0u
#define GPIO_DIR_OUTPUT         1u

/* ---- OLED (AHBOLED.v): the hardware does power-up and SSD1306 init ---- */
typedef struct {
    volatile uint32_t DATA;             /* 0x00 W: display RAM byte */
    volatile uint32_t CMD;              /* 0x04 W: SSD1306 command byte */
    volatile uint32_t CTRL;             /* 0x08 */
    volatile uint32_t STATUS;           /* 0x0C R */
} oled_regs_t;

#define OLED_CTRL_ENABLE        (1u << 0)
#define OLED_CTRL_IRQ_ENABLE    (1u << 1)
#define OLED_STATUS_TX_FULL     (1u << 0)
#define OLED_STATUS_TX_EMPTY    (1u << 1)
#define OLED_STATUS_SPI_BUSY    (1u << 2)
#define OLED_STATUS_READY       (1u << 3)

/* ---- NVIC (Cortex-M0 system space) ---- */
typedef struct {
    volatile uint32_t ISER;
} nvic_iser_t;

/* ---- Memory map (AHBDCD.v) ---- */
#define UART    ((uart_regs_t  *)0x51000000u)
#define TIMER   ((timer_regs_t *)0x52000000u)
#define GPIO    ((gpio_regs_t  *)0x53000000u)
#define OLED    ((oled_regs_t  *)0x54000000u)
#define NVIC_EN ((nvic_iser_t  *)0xE000E100u)

/* ---- Interrupt numbers (AHBLITE_SYS.v) ---- */
#define IRQN_TIMER      0u
#define IRQN_UART       1u
#define IRQN_OLED       2u
#define IRQN_SWITCH     3u

static inline void nvic_enable_irq(uint32_t irqn)
{
    NVIC_EN->ISER = 1u << irqn;
}

#endif
