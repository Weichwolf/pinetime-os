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
extern void rtc_init(void);
extern void battery_init(void);
extern void battery_sample(void);
extern void watchface_init(void);
extern void watchface_update(void);

/* Render API */
extern void render_frame(void (*draw_tile)(uint16_t *buf, uint16_t y, uint16_t h));
extern void watchface_draw_tile(uint16_t *buf, uint16_t y, uint16_t h);

/* RTC API */
extern uint8_t rtc_tick_pending(void);
extern void rtc_tick(void);

/* Event flags */
volatile uint32_t pending_events;

#define EV_TICK     (1 << 0)
#define EV_TOUCH    (1 << 1)
#define EV_BUTTON   (1 << 2)
#define EV_BLE      (1 << 3)
#define EV_RENDER   (1 << 4)

int main(void) {
    clock_init();
    gpio_init();
    spi_init();
    i2c_init();
    display_init();
    render_init();
    rtc_init();
    battery_init();
    battery_sample();
    watchface_init();

    gpio_backlight_set(2);

    /* Initial render */
    render_frame(watchface_draw_tile);

    /* Event loop */
    while (1) {
        (void)pending_events;
        pending_events = 0;

        if (rtc_tick_pending()) {
            rtc_tick();
            watchface_update();
            render_frame(watchface_draw_tile);
        }

        if (!pending_events)
            __WFE();
    }
}
