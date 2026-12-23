#include "oled.h"
#include "soc.h"

void oled_init(void)
{
    OLED->CTRL = OLED_CTRL_ENABLE;
}

bool oled_ready(void)
{
    return (OLED->STATUS & OLED_STATUS_READY) != 0u;
}

/* Send a full frame. Takes about 0.8 ms: the hardware inserts bus wait states
 * when its FIFO is full, so there is no need to poll the status. */
void oled_flush(const uint8_t fb[OLED_FB_SIZE])
{
    static const uint8_t window[] = {
        0x21u, 0u, OLED_WIDTH - 1u,     /* column range */
        0x22u, 0u, OLED_PAGES - 1u      /* page range   */
    };
    uint32_t i;

    for (i = 0u; i < sizeof window; i++) {
        OLED->CMD = window[i];
    }
    for (i = 0u; i < OLED_FB_SIZE; i++) {
        OLED->DATA = fb[i];
    }
}
