/*
 * How it works: the peripheral address ranges are mapped without access
 * rights. Each register access of the firmware raises SIGSEGV, the handler
 * passes it to the model, and the instruction is single-stepped (SIGTRAP).
 * The firmware runs in its own context and only gives control back to the
 * test when it executes WFI and the requested time has passed.
 */
#define _GNU_SOURCE
#include "soc_sim.h"
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <ucontext.h>
#include <unistd.h>
#include "cpu_ops.h"
#include "font.h"
#include "soc.h"

#define PAGE            4096u
#define FIFO_SIZE       16u
#define BYTE_MS         0.5216          /* 10 bits * 16 * 163 clocks at 50 MHz */
#define OLED_BOOT_MS    105.0
#define EFLAGS_TF       0x100

int firmware_main(void);
void Timer_ISR(void);
void UART_ISR(void);
void Switch_ISR(void);

static const uint32_t REGION[] = {
    0x51000000u, 0x52000000u, 0x53000000u, 0x54000000u, 0xE000E000u
};
#define REGION_COUNT    (sizeof REGION / sizeof REGION[0])

static double now_ms;
static double run_until_ms;
static ucontext_t test_context;
static ucontext_t firmware_context;
static char firmware_stack[256 * 1024];

/* CPU */
static bool irq_masked = true;
static uint32_t irq_enabled;
static bool switch_irq_pending;

/* Timer */
static uint32_t timer_load, timer_ctrl, timer_clear;
static bool timer_irq;
static double timer_next_ms;

/* GPIO */
static uint32_t wiring_in, wiring_out;
static uint32_t gpio_dir, gpio_out, gpio_in;

/* UART */
static uint8_t rx_fifo[FIFO_SIZE], tx_fifo[FIFO_SIZE];
static unsigned rx_count, tx_count;
static char pc_to_soc[4096];
static size_t pc_sent, pc_length;
static char soc_to_pc[1 << 16];
static size_t soc_length;

/* OLED */
static uint32_t oled_ctrl;
static uint8_t oled_ram[4][128];
static uint8_t oled_cmd[3];
static unsigned oled_cmd_count, oled_page, oled_column, oled_frames;

static void sim_fail(const char *reason, uint32_t address)
{
    printf("    simulator: %s (address 0x%08X, t = %.1f ms)\n", reason, address, now_ms);
    fflush(stdout);
    _exit(1);
}

/* ---- Peripheral registers ---- */

static uint32_t reg_read(uint32_t a)
{
    uint32_t value;

    switch (a) {
    case 0x51000000u:
        /* The RTL pops one byte per clock while the bus is stalled. */
        if (tx_count == FIFO_SIZE) sim_fail("UART DATA read while TX FIFO is full", a);
        if (rx_count == 0u) sim_fail("UART DATA read while RX FIFO is empty", a);
        value = rx_fifo[0];
        memmove(rx_fifo, rx_fifo + 1, FIFO_SIZE - 1u);
        rx_count--;
        return value;
    case 0x51000004u:
        return (rx_count == 0u ? UART_STATUS_RX_EMPTY : 0u) |
               (tx_count == FIFO_SIZE ? UART_STATUS_TX_FULL : 0u);
    case 0x52000000u: return timer_load;
    case 0x52000008u: return timer_ctrl;
    case 0x53000000u:
    case 0x53000004u: return (gpio_dir == GPIO_DIR_INPUT) ? gpio_in & wiring_in : gpio_out;
    case 0x54000008u: return oled_ctrl;
    case 0x5400000Cu:
        return OLED_STATUS_TX_EMPTY |
               ((oled_ctrl & 1u) != 0u && now_ms > OLED_BOOT_MS ? OLED_STATUS_READY : 0u);
    default:
        sim_fail("read of an unexpected register", a);
        return 0u;
    }
}

static void oled_data(uint32_t a, uint8_t value)
{
    if (now_ms <= OLED_BOOT_MS || (oled_ctrl & 1u) == 0u) sim_fail("OLED data before ready", a);
    oled_ram[oled_page][oled_column] = value;
    if (++oled_column == 128u) {
        oled_column = 0u;
        oled_page = (oled_page + 1u) % 4u;
        if (oled_page == 0u) oled_frames++;
    }
}

static void oled_command(uint32_t a, uint8_t value)
{
    oled_cmd[oled_cmd_count++] = value;
    if (oled_cmd_count == 3u) {
        oled_cmd_count = 0u;
        if (oled_cmd[0] == 0x21u) oled_column = oled_cmd[1] % 128u;
        else if (oled_cmd[0] == 0x22u) oled_page = oled_cmd[1] % 4u;
        else sim_fail("unknown OLED command", a);
    }
}

static void reg_write(uint32_t a, uint32_t v)
{
    switch (a) {
    case 0x51000000u:
        tx_fifo[tx_count++] = (uint8_t)v;
        if (tx_count == FIFO_SIZE) sim_fail("UART TX FIFO full: the bus would stall", a);
        break;
    case 0x52000000u: timer_load = v; break;
    case 0x52000008u:
        timer_ctrl = v;
        timer_next_ms = now_ms + (timer_load + 1.0) / (SOC_HCLK_HZ / 1000u);
        break;
    case 0x5200000Cu:
        timer_clear = v & 1u;
        if (timer_clear != 0u) timer_irq = false;
        break;
    case 0x53000000u:
        if (gpio_dir != GPIO_DIR_OUTPUT) sim_fail("LED write ignored, DIR is not 1", a);
        gpio_out = v;
        break;
    case 0x53000004u: gpio_dir = v; break;
    case 0x54000000u: oled_data(a, (uint8_t)v); break;
    case 0x54000004u: oled_command(a, (uint8_t)v); break;
    case 0x54000008u: oled_ctrl = v; break;
    case 0xE000E100u: irq_enabled |= v; break;
    default: sim_fail("write of an unexpected register", a);
    }
}

/* ---- Trapping of register accesses ---- */

static uint32_t trap_address;
static bool trap_is_write;

static void set_access(uint32_t address, int protection)
{
    mprotect((void *)(uintptr_t)(address & ~(PAGE - 1u)), PAGE, protection);
}

static void on_segv(int sig, siginfo_t *info, void *context)
{
    ucontext_t *uc = context;
    uintptr_t address = (uintptr_t)info->si_addr;
    bool known = false;

    (void)sig;
    for (unsigned i = 0; i < REGION_COUNT; i++) {
        known |= (address & ~(uintptr_t)(PAGE - 1u)) == REGION[i];
    }
    if (!known) sim_fail("access outside the memory map", (uint32_t)address);

    trap_address = (uint32_t)address;
    trap_is_write = (uc->uc_mcontext.gregs[REG_ERR] & 2) != 0;
    set_access(trap_address, PROT_READ | PROT_WRITE);
    if (!trap_is_write) {
        *(volatile uint32_t *)address = reg_read(trap_address);
    }
    uc->uc_mcontext.gregs[REG_EFL] |= EFLAGS_TF;
}

static void on_trap(int sig, siginfo_t *info, void *context)
{
    ucontext_t *uc = context;
    uint32_t value = *(volatile uint32_t *)(uintptr_t)trap_address;

    (void)sig;
    (void)info;
    uc->uc_mcontext.gregs[REG_EFL] &= ~(greg_t)EFLAGS_TF;
    set_access(trap_address, PROT_NONE);
    if (trap_is_write) reg_write(trap_address, value);
}

/* ---- CPU: replaces cpu_ops.s ---- */

static bool irq_pending(void)
{
    return ((irq_enabled & (1u << IRQN_TIMER)) != 0u && timer_irq) ||
           ((irq_enabled & (1u << IRQN_UART)) != 0u && rx_count != 0u) ||
           ((irq_enabled & (1u << IRQN_SWITCH)) != 0u && switch_irq_pending);
}

static void advance_time(void)
{
    now_ms += BYTE_MS;
    if (tx_count != 0u) {
        if (soc_length < sizeof soc_to_pc - 1u) soc_to_pc[soc_length++] = (char)tx_fifo[0];
        memmove(tx_fifo, tx_fifo + 1, FIFO_SIZE - 1u);
        tx_count--;
    }
    if (pc_sent < pc_length && rx_count < FIFO_SIZE) {
        rx_fifo[rx_count++] = (uint8_t)pc_to_soc[pc_sent++];
    }
    if ((timer_ctrl & TIMER_CTRL_ENABLE) != 0u && now_ms >= timer_next_ms) {
        timer_next_ms += (timer_load + 1.0) / (SOC_HCLK_HZ / 1000u);
        timer_irq = true;
    }
}

void cpu_irq_disable(void)
{
    irq_masked = true;
}

void cpu_irq_enable(void)
{
    unsigned count = 0u;

    irq_masked = false;
    while (irq_pending()) {
        if (++count > 20u) sim_fail("interrupt is never cleared", 0u);
        if ((irq_enabled & (1u << IRQN_TIMER)) != 0u && timer_irq) {
            Timer_ISR();
            if (timer_clear != 0u) sim_fail("timer CLEAR was left at 1", 0x5200000Cu);
        } else if ((irq_enabled & (1u << IRQN_UART)) != 0u && rx_count != 0u) {
            UART_ISR();
        } else {
            switch_irq_pending = false;
            Switch_ISR();
        }
    }
}

void cpu_wait_for_irq(void)
{
    if (!irq_masked) sim_fail("WFI with interrupts enabled (race)", 0u);
    while (!irq_pending()) {
        if (now_ms >= run_until_ms) swapcontext(&firmware_context, &test_context);
        advance_time();
    }
}

/* ---- Test interface ---- */

static void firmware_entry(void)
{
    firmware_main();
    sim_fail("main() returned", 0u);
}

void sim_start(uint32_t in, uint32_t out, uint32_t initial_inputs)
{
    struct sigaction action = { .sa_flags = SA_SIGINFO };

    wiring_in = in;
    wiring_out = out;
    gpio_in = initial_inputs;
    /* The edge detector starts from 0, so switches that are on raise IRQ3. */
    switch_irq_pending = (initial_inputs & 0xFu) != 0u;

    for (unsigned i = 0; i < REGION_COUNT; i++) {
        if (mmap((void *)(uintptr_t)REGION[i], PAGE, PROT_NONE,
                 MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) == MAP_FAILED) {
            sim_fail("mmap failed", REGION[i]);
        }
    }
    action.sa_sigaction = on_segv;
    sigaction(SIGSEGV, &action, NULL);
    action.sa_sigaction = on_trap;
    sigaction(SIGTRAP, &action, NULL);

    getcontext(&firmware_context);
    firmware_context.uc_stack.ss_sp = firmware_stack;
    firmware_context.uc_stack.ss_size = sizeof firmware_stack;
    firmware_context.uc_link = NULL;
    makecontext(&firmware_context, firmware_entry, 0);
}

void sim_run_ms(double ms)
{
    run_until_ms = now_ms + ms;
    swapcontext(&test_context, &firmware_context);
}

void sim_set_inputs(uint32_t bits)
{
    if (((bits ^ gpio_in) & 0xFu) != 0u) switch_irq_pending = true;
    gpio_in = bits;
}

void sim_uart_send(const char *text)
{
    size_t n = strlen(text);

    if (pc_length + n > sizeof pc_to_soc) sim_fail("test sends too much text", 0u);
    memcpy(pc_to_soc + pc_length, text, n);
    pc_length += n;
}

uint32_t sim_leds(void)
{
    return gpio_out & wiring_out;
}

const char *sim_uart_output(void)
{
    soc_to_pc[soc_length] = '\0';
    return soc_to_pc;
}

void sim_uart_clear(void)
{
    soc_length = 0u;
}

/* Find characters by comparing with the font; any gap becomes one space. */
const char *sim_oled_text(unsigned page)
{
    static char text[64];
    const uint8_t *row = oled_ram[page];
    unsigned n = 0u;
    unsigned x = 0u;

    while (x + FONT_COLUMNS <= 128u && n < sizeof text - 2u) {
        char found = '\0';

        for (int c = FONT_FIRST + 1; c <= FONT_LAST && found == '\0'; c++) {
            if (memcmp(row + x, FONT[c - FONT_FIRST], FONT_COLUMNS) == 0) found = (char)c;
        }
        if (found != '\0') {
            text[n++] = found;
            x += FONT_COLUMNS + 1u;
        } else {
            if (n != 0u && text[n - 1u] != ' ') text[n++] = ' ';
            x++;
        }
    }
    while (n != 0u && text[n - 1u] == ' ') n--;
    text[n] = '\0';
    return text;
}

unsigned sim_oled_frames(void)
{
    return oled_frames;
}
