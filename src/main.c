#include "nrf52.h"
#include <stdint.h>

/* Module inits */
extern void clock_init(void);
extern void gpio_init(void);
extern void gpio_backlight_set(uint8_t level);
extern void spi_init(void);
extern void i2c_init(void);
extern void display_init(void);
extern void display_sleep(void);
extern void display_wake(void);
extern void render_init(void);
extern void rtc_init(void);
extern void battery_init(void);
extern void battery_sample(void);
extern void watchface_init(void);
extern void watchface_update(void);
extern void touch_init(void);
extern void accel_init(void);
extern uint8_t accel_wrist_woke(void);
extern void paddle_tick(void);
extern void hr_init(void);
extern void hr_sample(void);
extern void hr_tick(void);
extern void hrview_update(void);
extern void steps_update(void);
extern void hr_screen_update(void);
extern void notify_clear(void);
extern void flash_init(void);
extern void flash_load_settings(void);
extern void flash_save_settings(void);
extern void music_init(void);
extern void ui_init(void);
extern void ble_init(void);
extern void ble_start_advertising(void);
extern void ble_handle(void);

/* Touch API */
extern uint8_t touch_handle(void);

/* UI API */
extern void ui_handle_gesture(uint8_t gesture);
extern void ui_handle_button(void);
extern void ui_render(void);
extern void ui_mark_dirty(void);
extern uint8_t ui_current_screen(void);
extern void ui_check_notifications(void);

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
#define EV_HR       (1 << 5)

/* MCUboot boot confirmation — write 0x01 to image_ok (0x7BFE8) */
#define MCUBOOT_IMAGE_OK_ADDR  0x0007BFE8
static void boot_confirm(void) {
    volatile uint32_t *p = (volatile uint32_t *)MCUBOOT_IMAGE_OK_ADDR;
    if (*p == 1) return; /* Already confirmed */
    NVMC_CONFIG = 1;     /* Write enable */
    while (!NVMC_READY);
    *p = 1;
    while (!NVMC_READY);
    NVMC_CONFIG = 0;     /* Read-only */
}

/* Watchdog */
static void wdt_init(void) {
    WDT_CRV = 5 * 32768;  /* 5 second timeout */
    WDT_RREN = 1;          /* Enable reload register 0 */
    WDT_CONFIG = 1;        /* Run during sleep */
    WDT_TASKS_START = 1;
}

static void wdt_feed(void) {
    WDT_RR(0) = 0x6E524635; /* Magic reload value */
}

/* Sleep management */
#define SLEEP_TIMEOUT  60  /* seconds of inactivity before display sleep */
static uint8_t idle_seconds;
static uint8_t display_asleep;

static void enter_sleep(void) {
    if (display_asleep) return;
    display_asleep = 1;
    gpio_backlight_set(0);
    display_sleep();
}

static void wake_up(void) {
    if (!display_asleep) return;
    display_asleep = 0;
    display_wake();
    gpio_backlight_set(2);
    watchface_update();
    ui_mark_dirty();
    ui_render();
}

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
    notify_clear();
    music_init();
    flash_init();
    watchface_init();
    ui_init();
    ble_init();
    ble_start_advertising();

    wdt_init();
    gpio_backlight_set(2);
    flash_load_settings(); /* Restore brightness + watchface after all inits */
    idle_seconds = 0;
    display_asleep = 0;

    /* Confirm MCUboot image after successful init (safe: no-op if already confirmed or no MCUboot) */
    boot_confirm();

    /* Initial render */
    ui_mark_dirty();
    ui_render();

    /* Event loop */
    while (1) {
        uint32_t ev = pending_events;
        pending_events = 0;

        if (ev & EV_TOUCH) {
            idle_seconds = 0;
            if (display_asleep) {
                wake_up();
                touch_handle(); /* consume the wake gesture */
            } else {
                uint8_t gesture = touch_handle();
                if (gesture)
                    ui_handle_gesture(gesture);
            }
        }

        if (ev & EV_BUTTON) {
            idle_seconds = 0;
            if (display_asleep)
                wake_up();
            else
                ui_handle_button();
        }

        /* Wrist-wake: accel interrupt wakes display */
        if (accel_wrist_woke() && display_asleep) {
            idle_seconds = 0;
            wake_up();
        }

        if (rtc_tick_pending()) {
            rtc_tick();
            idle_seconds++;
            hr_tick();
            battery_sample();
            if (!display_asleep) {
                if (idle_seconds >= SLEEP_TIMEOUT) {
                    enter_sleep();
                } else {
                    uint8_t scr = ui_current_screen();
                    if (scr == 0) { watchface_update(); ui_mark_dirty(); }
                    else if (scr == 5) { hr_screen_update(); ui_mark_dirty(); } /* SCREEN_HEARTRATE */
                }
            }
        }

        if (ev & EV_HR) {
            hr_sample();
            hrview_update(); /* FFT + spectrogram when new PPG data */
        }

        if (!display_asleep) {
            uint8_t scr = ui_current_screen();
            if (scr == 9) { /* SCREEN_PADDLE */
                paddle_tick();
                idle_seconds = 0;
            } else if (scr == 4) { /* SCREEN_STEPS — live update */
                steps_update();
                ui_mark_dirty();
            } else if (scr == 2) { /* SCREEN_HRVIEW — live update */
                ui_mark_dirty();
            }
            ble_handle();
            ui_check_notifications();
            ui_render();
        }

        wdt_feed();

        if (!pending_events)
            __WFE(); /* CPU sleeps until IRQ (RTC, touch, button, accel, BLE) */
    }
}
