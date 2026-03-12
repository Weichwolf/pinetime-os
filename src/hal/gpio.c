#include "nrf52.h"

void gpio_init(void) {
    /* All output pins — set DIR register (emulator reads DIR, not PIN_CNF) */
    uint32_t out_mask =
        (1 << PIN_LCD_CS) | (1 << PIN_LCD_DC) | (1 << PIN_LCD_RST) |
        (1 << PIN_LCD_BL_LO) | (1 << PIN_LCD_BL_MID) | (1 << PIN_LCD_BL_HI) |
        (1 << PIN_MOTOR) | (1 << PIN_TOUCH_RST) | (1 << PIN_SPI_FLASH_CS);
    GPIO_DIRSET = out_mask;

    /* PIN_CNF: output config */
    GPIO_PIN_CNF(PIN_LCD_CS)  = PIN_CNF_DIR_OUTPUT;
    GPIO_PIN_CNF(PIN_LCD_DC)  = PIN_CNF_DIR_OUTPUT;
    GPIO_PIN_CNF(PIN_LCD_RST) = PIN_CNF_DIR_OUTPUT;
    GPIO_PIN_CNF(PIN_LCD_BL_LO)  = PIN_CNF_DIR_OUTPUT;
    GPIO_PIN_CNF(PIN_LCD_BL_MID) = PIN_CNF_DIR_OUTPUT;
    GPIO_PIN_CNF(PIN_LCD_BL_HI)  = PIN_CNF_DIR_OUTPUT;
    GPIO_PIN_CNF(PIN_MOTOR) = PIN_CNF_DIR_OUTPUT;
    GPIO_PIN_CNF(PIN_TOUCH_RST) = PIN_CNF_DIR_OUTPUT;
    GPIO_PIN_CNF(PIN_SPI_FLASH_CS) = PIN_CNF_DIR_OUTPUT;

    /* PIN_CNF: input config */
    GPIO_PIN_CNF(PIN_BUTTON) = PIN_CNF_DIR_INPUT | PIN_CNF_INPUT_CONNECT | PIN_CNF_PULL_UP;
    GPIO_PIN_CNF(PIN_TOUCH_IRQ) = PIN_CNF_DIR_INPUT | PIN_CNF_INPUT_CONNECT;

    /* Initial output state */
    GPIO_OUTSET = (1 << PIN_LCD_CS) | (1 << PIN_LCD_RST) |
                  (1 << PIN_LCD_BL_LO) | (1 << PIN_LCD_BL_MID) | (1 << PIN_LCD_BL_HI) |
                  (1 << PIN_TOUCH_RST) | (1 << PIN_SPI_FLASH_CS);
    GPIO_OUTCLR = (1 << PIN_MOTOR);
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
