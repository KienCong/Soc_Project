#include "uart.h"
#include "soc.h"

/* Buffer sizes must be powers of two. */
#define RX_SIZE     64u
#define TX_SIZE     1024u

/*
 * Bytes sent per 10 ms tick. The line sends 19 bytes in 10 ms, so the 16-byte
 * FIFO is always empty again at the next tick. Sending only 15 means it never
 * becomes full; a full TX FIFO stalls the whole AHB bus (HREADYOUT = ~tx_full).
 */
#define TX_BYTES_PER_TICK   15u

/* Ring buffers with free-running indexes: one writer, one reader each. */
static volatile uint8_t rx_buf[RX_SIZE];
static volatile uint32_t rx_head;       /* written by UART_ISR */
static volatile uint32_t rx_tail;       /* written by the main loop */

static volatile uint8_t tx_buf[TX_SIZE];
static volatile uint32_t tx_head;       /* written by the main loop */
static volatile uint32_t tx_tail;       /* written by Timer_ISR */

void uart_init(void)
{
    nvic_enable_irq(IRQN_UART);
}

void uart_on_irq(void)
{
    /* The interrupt stays active until the RX FIFO is empty. */
    while ((UART->STATUS & UART_STATUS_RX_EMPTY) == 0u) {
        uint8_t byte = (uint8_t)UART->DATA;

        if (rx_head - rx_tail < RX_SIZE) {
            rx_buf[rx_head % RX_SIZE] = byte;
            rx_head = rx_head + 1u;
        }
    }
}

void uart_on_tick(void)
{
    uint32_t n;

    for (n = 0u; n < TX_BYTES_PER_TICK && tx_tail != tx_head; n++) {
        UART->DATA = tx_buf[tx_tail % TX_SIZE];
        tx_tail = tx_tail + 1u;
    }
}

bool uart_get_char(char *c)
{
    if (rx_tail == rx_head) {
        return false;
    }
    *c = (char)rx_buf[rx_tail % RX_SIZE];
    rx_tail = rx_tail + 1u;
    return true;
}

void uart_put_char(char c)
{
    if (uart_tx_free() == 0u) {
        return;
    }
    tx_buf[tx_head % TX_SIZE] = (uint8_t)c;
    tx_head = tx_head + 1u;
}

uint32_t uart_tx_free(void)
{
    return TX_SIZE - (tx_head - tx_tail);
}
