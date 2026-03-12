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
extern void touch_init(void);
extern void accel_init(void);
extern void hr_init(void);
extern void notify_init(void);
extern void music_init(void);
extern void ui_init(void);
extern void ble_init(void);
extern void ble_start_advertising(void);
extern void ble_handle(void);

/* Touch API */
extern uint8_t touch_handle(void);

/* UI API */
extern void ui_handle_gesture(uint8_t gesture);
extern void ui_render(void);
extern void ui_mark_dirty(void);
extern uint8_t ui_current_screen(void);

/* RTC API */
extern uint8_t rtc_tick_pending(void);
extern void rtc_tick(void);

/* Event flags (shared with IRQ handlers) */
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
    touch_init();
    accel_init();
    hr_init();
    notify_init();
    music_init();
    watchface_init();
    ui_init();
    ble_init();
    ble_start_advertising();

    gpio_backlight_set(2);

    /* Initial render */
    ui_mark_dirty();
    ui_render();

    /* Event loop */
    while (1) {
        uint32_t ev = pending_events;
        pending_events = 0;

        if (ev & EV_TOUCH) {
            uint8_t gesture = touch_handle();
            if (gesture)
                ui_handle_gesture(gesture);
        }

        if (rtc_tick_pending()) {
            rtc_tick();
            /* Only update watchface on tick if it's the active screen */
            if (ui_current_screen() == 0) {
                watchface_update();
                ui_mark_dirty();
            }
        }

        ble_handle();

        ui_render();

        if (!pending_events)
            __WFE();
    }
}
