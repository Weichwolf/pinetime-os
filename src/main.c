#include "nrf52.h"
#include <stdint.h>

/* Module inits */
extern void clock_init(void);
extern void gpio_init(void);
extern void gpio_backlight_set(uint8_t level);
extern void spi_init(void);
extern void i2c_init(void);
extern void display_init(void);
extern void render_init(void);

/* Render API */
extern void render_frame(void (*draw_tile)(uint16_t *buf, uint16_t y, uint16_t h));

/* Gradient */
extern void gradient_fill_v(uint16_t *buf, uint16_t w, uint16_t h,
                            uint16_t c_top, uint16_t c_bot,
                            uint16_t y_off, uint16_t y_total);

/* Event flags */
volatile uint32_t pending_events;

#define EV_TICK     (1 << 0)
#define EV_TOUCH    (1 << 1)
#define EV_BUTTON   (1 << 2)
#define EV_BLE      (1 << 3)
#define EV_RENDER   (1 << 4)

/* Gradient colors: deep blue → dark purple */
#define COLOR_TOP   0x000F  /* dark blue */
#define COLOR_BOT   0x4008  /* dark purple */

static void draw_gradient_tile(uint16_t *buf, uint16_t y, uint16_t h) {
    gradient_fill_v(buf, 240, h, COLOR_TOP, COLOR_BOT, y, 240);
}

int main(void) {
    clock_init();
    gpio_init();
    spi_init();
    i2c_init();
    display_init();
    render_init();

    gpio_backlight_set(2);

    /* Draw gradient background */
    render_frame(draw_gradient_tile);

    /* Event loop */
    while (1) {
        uint32_t events = pending_events;
        pending_events = 0;

        (void)events;

        if (!pending_events)
            __WFE();
    }
}
