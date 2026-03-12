#include "nrf52.h"

/* Module inits */
extern void clock_init(void);
extern void gpio_init(void);
extern void gpio_backlight_set(uint8_t level);
extern void spi_init(void);
extern void i2c_init(void);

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

    /* Backlight on (low level) so we can see something */
    gpio_backlight_set(1);

    /* Phase 1: just halt successfully — peripherals initialized */
    while (1) {
        uint32_t events = pending_events;
        pending_events = 0;

        (void)events;

        if (!pending_events)
            __WFE();
    }
}
