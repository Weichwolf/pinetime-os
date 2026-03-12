#include "nrf52.h"

void gpio_init(void) {
    /* LCD control pins: output, push-pull */
    GPIO_PIN_CNF(PIN_LCD_CS)  = PIN_CNF_DIR_OUTPUT;
    GPIO_PIN_CNF(PIN_LCD_DC)  = PIN_CNF_DIR_OUTPUT;
    GPIO_PIN_CNF(PIN_LCD_RST) = PIN_CNF_DIR_OUTPUT;

    /* LCD CS high (deselected), RST high (not reset) */
    GPIO_OUTSET = (1 << PIN_LCD_CS) | (1 << PIN_LCD_RST);

    /* Backlight pins: output, all off initially */
    GPIO_PIN_CNF(PIN_LCD_BL_LO)  = PIN_CNF_DIR_OUTPUT;
    GPIO_PIN_CNF(PIN_LCD_BL_MID) = PIN_CNF_DIR_OUTPUT;
    GPIO_PIN_CNF(PIN_LCD_BL_HI)  = PIN_CNF_DIR_OUTPUT;
    GPIO_OUTSET = (1 << PIN_LCD_BL_LO) | (1 << PIN_LCD_BL_MID) | (1 << PIN_LCD_BL_HI);

    /* Button: input with pull-up (active low on PineTime) */
    GPIO_PIN_CNF(PIN_BUTTON) = PIN_CNF_DIR_INPUT | PIN_CNF_INPUT_CONNECT | PIN_CNF_PULL_UP;

    /* Motor: output, off */
    GPIO_PIN_CNF(PIN_MOTOR) = PIN_CNF_DIR_OUTPUT;
    GPIO_OUTCLR = (1 << PIN_MOTOR);

    /* Touch reset: output, hold high */
    GPIO_PIN_CNF(PIN_TOUCH_RST) = PIN_CNF_DIR_OUTPUT;
    GPIO_OUTSET = (1 << PIN_TOUCH_RST);

    /* Touch IRQ: input */
    GPIO_PIN_CNF(PIN_TOUCH_IRQ) = PIN_CNF_DIR_INPUT | PIN_CNF_INPUT_CONNECT;

    /* SPI Flash CS: output, high (deselected) */
    GPIO_PIN_CNF(PIN_SPI_FLASH_CS) = PIN_CNF_DIR_OUTPUT;
    GPIO_OUTSET = (1 << PIN_SPI_FLASH_CS);
}

void gpio_backlight_set(uint8_t level) {
    /* PineTime backlight: active low — clear = on, set = off */
    uint32_t mask_lo  = 1 << PIN_LCD_BL_LO;
    uint32_t mask_mid = 1 << PIN_LCD_BL_MID;
    uint32_t mask_hi  = 1 << PIN_LCD_BL_HI;

    /* All off first */
    GPIO_OUTSET = mask_lo | mask_mid | mask_hi;

    /* level 0=off, 1=low, 2=mid, 3=high */
    if (level >= 1) GPIO_OUTCLR = mask_lo;
    if (level >= 2) GPIO_OUTCLR = mask_mid;
    if (level >= 3) GPIO_OUTCLR = mask_hi;
}
