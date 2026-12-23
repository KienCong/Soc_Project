#include "display.h"
#include "config.h"
#include "font.h"
#include "oled.h"

#define CHAR_WIDTH      6u                      /* 5 columns + 1 space */
#define ARROW_WIDTH     7u

/* Progress bar and door drawing area: the two middle pages */
#define BAR_WIDTH       120u
#define BAR_LEFT        ((OLED_WIDTH - BAR_WIDTH) / 2u)
#define DOOR_PANEL      28u                     /* width of one door panel */
#define DOOR_CENTER     (OLED_WIDTH / 2u)

/* Frame buffer: 4 pages of 128 columns, bit 0 of a byte is the top row */
static uint8_t fb[OLED_FB_SIZE];

static const uint8_t ARROW_UP[ARROW_WIDTH]   = { 0x10, 0x18, 0x1C, 0x1E, 0x1C, 0x18, 0x10 };
static const uint8_t ARROW_DOWN[ARROW_WIDTH] = { 0x04, 0x0C, 0x1C, 0x3C, 0x1C, 0x0C, 0x04 };

/* ---- Drawing helpers ---- */

static void clear(void)
{
    uint32_t i;

    for (i = 0u; i < OLED_FB_SIZE; i++) {
        fb[i] = 0u;
    }
}

static void put_column(uint32_t page, uint32_t x, uint8_t bits)
{
    if (x < OLED_WIDTH) {
        fb[page * OLED_WIDTH + x] = bits;
    }
}

static void draw_char(uint32_t page, uint32_t x, char c)
{
    uint32_t i;

    if (c < FONT_FIRST || c > FONT_LAST) {
        return;
    }
    for (i = 0u; i < FONT_COLUMNS; i++) {
        put_column(page, x + i, FONT[c - FONT_FIRST][i]);
    }
}

static void draw_text(uint32_t page, uint32_t x, const char *s)
{
    while (*s != '\0') {
        draw_char(page, x, *s++);
        x += CHAR_WIDTH;
    }
}

static void draw_centered(uint32_t page, const char *s)
{
    uint32_t n = 0u;

    while (s[n] != '\0') {
        n++;
    }
    draw_text(page, (OLED_WIDTH - n * CHAR_WIDTH) / 2u, s);
}

/* Floor number as shown to the user: "02" */
static void draw_floor_number(uint32_t page, uint32_t x, uint32_t floor)
{
    draw_char(page, x, '0');
    draw_char(page, x + CHAR_WIDTH, (char)('1' + floor));
}

static void draw_floor_title(uint32_t floor)
{
    draw_text(0u, 40u, "FLOOR");
    draw_floor_number(0u, 40u + 6u * CHAR_WIDTH, floor);
}

/* ---- Screens ---- */

/* Travel progress: filled part, then a dotted part, inside a frame */
static void draw_progress(uint32_t travel)
{
    uint32_t filled = travel * BAR_WIDTH / TRAVEL_TICKS;
    uint32_t x;

    for (x = 0u; x < BAR_WIDTH; x++) {
        uint8_t top;
        uint8_t bottom;

        if (x == 0u || x == BAR_WIDTH - 1u || x < filled) {
            top = 0xF8u;
            bottom = 0x1Fu;
        } else {
            top = (x % 2u != 0u) ? 0xA8u : 0x08u;
            bottom = (x % 2u != 0u) ? 0x1Au : 0x10u;
        }
        put_column(1u, BAR_LEFT + x, top);
        put_column(2u, BAR_LEFT + x, bottom);
    }
}

static void draw_moving(const elevator_t *e)
{
    const uint8_t *arrow = (e->direction == DIR_UP) ? ARROW_UP : ARROW_DOWN;
    uint32_t phase = (e->time / DISPLAY_TICKS) % 4u;    /* moving arrow */
    uint32_t requests = e->requests;
    uint32_t floor = e->target;
    direction_t dir = e->direction;
    uint32_t x = 40u;
    uint32_t i;

    for (i = 0u; i < ARROW_WIDTH; i++) {
        uint32_t bits = arrow[i];

        bits = (e->direction == DIR_UP) ? (bits << 2) >> phase : (bits >> 2) << phase;
        put_column(0u, BAR_LEFT + i, (uint8_t)bits);
    }
    draw_text(0u, 16u, (e->direction == DIR_UP) ? "UP" : "DOWN");
    draw_text(0u, 76u, "FLOOR");
    draw_floor_number(0u, 76u + 6u * CHAR_WIDTH, e->floor);

    draw_progress(e->travel);

    /* Next stops, in the order in which they will be served */
    draw_text(3u, BAR_LEFT, "NEXT:");
    while (floor != FLOOR_NONE) {
        draw_floor_number(3u, x, floor);
        x += 4u * CHAR_WIDTH;
        requests &= ~FLOOR_BIT(floor);
        dir = scheduler_direction(floor, dir, requests);
        floor = scheduler_next_stop(floor, dir, requests);
    }
}

/* Two sliding panels; the gap in the middle is proportional to e->door */
static void draw_door(const elevator_t *e)
{
    uint32_t gap = e->door * DOOR_PANEL / DOOR_MOVE_TICKS;
    uint32_t i;

    for (i = gap; i < DOOR_PANEL; i++) {
        uint8_t top = (i == gap || i == DOOR_PANEL - 1u) ? 0xFEu : 0x02u;
        uint8_t bottom = (i == gap || i == DOOR_PANEL - 1u) ? 0x7Fu : 0x40u;

        put_column(1u, DOOR_CENTER + i, top);
        put_column(2u, DOOR_CENTER + i, bottom);
        put_column(1u, DOOR_CENTER - 1u - i, top);
        put_column(2u, DOOR_CENTER - 1u - i, bottom);
    }
    /* Door frame */
    put_column(1u, DOOR_CENTER + DOOR_PANEL + 1u, 0xFFu);
    put_column(2u, DOOR_CENTER + DOOR_PANEL + 1u, 0xFFu);
    put_column(1u, DOOR_CENTER - DOOR_PANEL - 2u, 0xFFu);
    put_column(2u, DOOR_CENTER - DOOR_PANEL - 2u, 0xFFu);
}

static void draw_at_floor(const elevator_t *e)
{
    const char *text;

    switch (e->state) {
    case ELEV_DOOR_OPENING: text = "DOOR OPENING"; break;
    case ELEV_DOOR_OPEN:    text = "DOOR OPEN";    break;
    case ELEV_DOOR_CLOSING: text = "DOOR CLOSING"; break;
    default:                text = "READY";        break;
    }
    draw_floor_title(e->floor);
    draw_door(e);
    draw_centered(3u, text);
}

static void draw_warning(const char *reason, const char *advice)
{
    draw_centered(0u, "!! WARNING !!");
    draw_centered(1u, reason);
    draw_centered(3u, advice);
}

void display_update(const elevator_t *e)
{
    if (!oled_ready()) {
        return;
    }
    clear();

    /* Most important information first */
    if ((e->conditions & COND_EMERGENCY) != 0u) {
        draw_warning("EMERGENCY STOP", "ELEVATOR HALTED");
    } else if ((e->conditions & COND_OVERLOAD) != 0u) {
        draw_warning("OVERLOAD", "PLEASE WAIT");
    } else if ((e->conditions & COND_OBSTACLE) != 0u) {
        draw_warning("DOOR OBSTACLE", "CLEAR THE DOOR");
    } else if ((e->conditions & COND_MAINTENANCE) != 0u) {
        draw_warning("MAINTENANCE", "OUT OF SERVICE");
    } else if (e->state == ELEV_MOVING) {
        draw_moving(e);
    } else {
        draw_at_floor(e);
    }
    oled_flush(fb);
}
