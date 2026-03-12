#include "nrf52.h"
#include <stdint.h>

/* CST816S I2C address */
#define CST816S_ADDR    0x15

/* Register offsets */
#define REG_GESTURE     0x01
#define REG_FINGER_NUM  0x02
#define REG_XH          0x03
#define REG_XL          0x04
#define REG_YH          0x05
#define REG_YL          0x06
#define REG_CHIP_ID     0xA7

/* Gesture codes */
#define GESTURE_NONE        0x00
#define GESTURE_SWIPE_DOWN  0x01
#define GESTURE_SWIPE_UP    0x02
#define GESTURE_SWIPE_LEFT  0x03
#define GESTURE_SWIPE_RIGHT 0x04
#define GESTURE_TAP         0x05

extern int i2c_write_read(uint8_t addr, const uint8_t *tx, uint32_t tx_len,
                          uint8_t *rx, uint32_t rx_len);

/* Touch state */
static uint8_t last_gesture;
static uint16_t last_x, last_y;
static uint8_t touched;

/* Public gesture enum (matches CST816S codes) */
enum touch_gesture {
    TOUCH_NONE        = 0,
    TOUCH_SWIPE_DOWN  = 1,
    TOUCH_SWIPE_UP    = 2,
    TOUCH_SWIPE_LEFT  = 3,
    TOUCH_SWIPE_RIGHT = 4,
    TOUCH_TAP         = 5
};

void touch_init(void) {
    /* Reset touch controller */
    GPIO_OUTCLR = (1 << PIN_TOUCH_RST);
    for (volatile int i = 0; i < 10000; i++);
    GPIO_OUTSET = (1 << PIN_TOUCH_RST);
    for (volatile int i = 0; i < 50000; i++);

    /* Setup GPIOTE for touch IRQ on pin 28 (active low, falling edge) */
    GPIOTE_CONFIG(0) = GPIOTE_MODE_EVENT | (PIN_TOUCH_IRQ << 8) | GPIOTE_POLARITY_HITOLO;
    /* Button on pin 13 (active low with pull-up, falling edge = press) */
    GPIOTE_CONFIG(2) = GPIOTE_MODE_EVENT | (PIN_BUTTON << 8) | GPIOTE_POLARITY_HITOLO;
    GPIOTE_INTENSET = (1 << 0) | (1 << 2); /* Channel 0 + 2 */

    /* Enable GPIOTE IRQ in NVIC */
    NVIC_ISER(0) = (1 << IRQ_GPIOTE);

    last_gesture = GESTURE_NONE;
    last_x = 0;
    last_y = 0;
    touched = 0;
}

/* Read touch data from CST816S via I2C */
static void touch_read(void) {
    uint8_t reg = REG_GESTURE;
    uint8_t data[6];

    if (i2c_write_read(CST816S_ADDR, &reg, 1, data, 6) < 0)
        return;

    last_gesture = data[0];                          /* Gesture ID */
    touched = data[1];                               /* Finger count */
    last_x = ((data[2] & 0x0F) << 8) | data[3];    /* X coordinate */
    last_y = ((data[4] & 0x0F) << 8) | data[5];    /* Y coordinate */
}

/* Called from event loop on EV_TOUCH */
uint8_t touch_handle(void) {
    touch_read();
    return last_gesture;
}

uint16_t touch_x(void) { return last_x; }
uint16_t touch_y(void) { return last_y; }
uint8_t touch_active(void) { return touched; }

/* Accel wrist-wake */
extern void accel_set_wrist_wake(void);

/* GPIOTE IRQ handler — touch (ch0), accel (ch1), button (ch2) */
extern volatile uint32_t pending_events;
#define EV_TOUCH  (1 << 1)
#define EV_BUTTON (1 << 2)

void GPIOTE_IRQHandler(void) {
    if (GPIOTE_EVENTS_IN(0)) {
        GPIOTE_EVENTS_IN(0) = 0;
        pending_events |= EV_TOUCH;
        __SEV();
    }
    if (GPIOTE_EVENTS_IN(1)) {
        GPIOTE_EVENTS_IN(1) = 0;
        accel_set_wrist_wake();
        pending_events |= EV_TOUCH; /* Reuse touch event to trigger wake */
        __SEV();
    }
    if (GPIOTE_EVENTS_IN(2)) {
        GPIOTE_EVENTS_IN(2) = 0;
        pending_events |= EV_BUTTON;
        __SEV();
    }
}
