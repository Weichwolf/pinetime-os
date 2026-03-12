#include "nrf52.h"

extern void spi_tx(const uint8_t *data, uint32_t len);
extern void spi_wait(void);

/* DC pin: low = command, high = data */
static void lcd_dc_cmd(void)  { GPIO_OUTCLR = (1 << PIN_LCD_DC); }
static void lcd_dc_data(void) { GPIO_OUTSET = (1 << PIN_LCD_DC); }
static void lcd_cs_lo(void)   { GPIO_OUTCLR = (1 << PIN_LCD_CS); }
static void lcd_cs_hi(void)   { GPIO_OUTSET = (1 << PIN_LCD_CS); }

static void lcd_cmd(uint8_t cmd) {
    lcd_dc_cmd();
    spi_tx(&cmd, 1);
}

static void lcd_data(const uint8_t *data, uint32_t len) {
    lcd_dc_data();
    spi_tx(data, len);
}

static void lcd_cmd_data(uint8_t cmd, const uint8_t *data, uint32_t len) {
    lcd_cmd(cmd);
    if (len) lcd_data(data, len);
}

void display_init(void) {
    /* Hardware reset */
    GPIO_OUTCLR = (1 << PIN_LCD_RST);
    for (volatile int i = 0; i < 10000; i++);
    GPIO_OUTSET = (1 << PIN_LCD_RST);
    for (volatile int i = 0; i < 10000; i++);

    lcd_cs_lo();

    /* SWRESET */
    lcd_cmd(0x01);
    for (volatile int i = 0; i < 50000; i++);

    /* SLPOUT */
    lcd_cmd(0x11);
    for (volatile int i = 0; i < 50000; i++);

    /* COLMOD: RGB565 */
    lcd_cmd_data(0x3A, (uint8_t[]){0x05}, 1);

    /* MADCTL: RGB order, no rotation */
    lcd_cmd_data(0x36, (uint8_t[]){0x00}, 1);

    /* INVON — PineTime display needs inversion */
    lcd_cmd(0x21);

    /* DISPON */
    lcd_cmd(0x29);
}

void display_sleep(void) {
    lcd_cs_lo();
    lcd_cmd(0x28); /* DISPOFF */
    lcd_cmd(0x10); /* SLPIN */
    lcd_cs_hi();
}

void display_wake(void) {
    lcd_cs_lo();
    lcd_cmd(0x11); /* SLPOUT */
    for (volatile int i = 0; i < 50000; i++);
    lcd_cmd(0x29); /* DISPON */
}

void display_set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
    uint8_t caset[] = { x0 >> 8, x0 & 0xFF, x1 >> 8, x1 & 0xFF };
    uint8_t raset[] = { y0 >> 8, y0 & 0xFF, y1 >> 8, y1 & 0xFF };

    lcd_cmd_data(0x2A, caset, 4); /* CASET */
    lcd_cmd_data(0x2B, raset, 4); /* RASET */
    lcd_cmd(0x2C);                /* RAMWR */
}

void display_send_pixels(const uint8_t *data, uint32_t len) {
    lcd_dc_data();
    spi_tx(data, len);
}

void display_send_pixels_dma(const uint8_t *data, uint32_t len) {
    extern void spi_tx_dma(const uint8_t *data, uint32_t len);
    lcd_dc_data();
    spi_tx_dma(data, len);
}
