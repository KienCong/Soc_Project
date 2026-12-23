/* OLED driver (AHBOLED, SSD1306 128x32) */
#ifndef OLED_H
#define OLED_H

#include <stdbool.h>
#include <stdint.h>

#define OLED_WIDTH      128u
#define OLED_PAGES      4u          /* 1 page = 8 pixel rows */
#define OLED_FB_SIZE    (OLED_WIDTH * OLED_PAGES)

void oled_init(void);
bool oled_ready(void);                          /* power-up takes about 100 ms */
void oled_flush(const uint8_t fb[OLED_FB_SIZE]);

#endif
