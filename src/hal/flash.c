#include "nrf52.h"
#include <stdint.h>

/* External SPI NOR flash (XT25F32B) shares SPI bus with display.
   MISO on pin 4, CS on pin 5. */
#define SPI_BASE    SPIM0_BASE
#define PIN_MISO    4

#define CMD_READ_STATUS  0x05
#define CMD_WRITE_ENABLE 0x06
#define CMD_READ_DATA    0x03
#define CMD_PAGE_PROGRAM 0x02
#define CMD_SECTOR_ERASE 0x20

/* Settings stored at sector 0 (address 0x000000) */
#define SETTINGS_ADDR    0x000000
#define SETTINGS_MAGIC   0x50494E45 /* "PINE" */

typedef struct {
    uint32_t magic;
    uint8_t  brightness;
    uint8_t  watchface_id;
    uint8_t  reserved[26]; /* pad to 32 bytes */
} settings_t;

static void flash_cs_lo(void) { GPIO_OUTCLR = (1 << PIN_SPI_FLASH_CS); }
static void flash_cs_hi(void) { GPIO_OUTSET = (1 << PIN_SPI_FLASH_CS); }

/* Enable MISO for flash reads, disable after */
static void flash_spi_setup(void) {
    SPIM_PSEL_MISO(SPI_BASE) = PIN_MISO;
}

static void flash_spi_teardown(void) {
    SPIM_PSEL_MISO(SPI_BASE) = 0xFFFFFFFF;
}

static void spi_xfer(const uint8_t *tx, uint32_t tx_len,
                     uint8_t *rx, uint32_t rx_len) {
    SPIM_TXD_PTR(SPI_BASE) = (uint32_t)tx;
    SPIM_TXD_MAXCNT(SPI_BASE) = tx_len;
    SPIM_RXD_PTR(SPI_BASE) = (uint32_t)rx;
    SPIM_RXD_MAXCNT(SPI_BASE) = rx_len;
    SPIM_EVENTS_END(SPI_BASE) = 0;
    SPIM_TASKS_START(SPI_BASE) = 1;
    while (!SPIM_EVENTS_END(SPI_BASE));
}

static void flash_wait_busy(void) {
    uint8_t cmd = CMD_READ_STATUS;
    uint8_t status;
    for (int i = 0; i < 100000; i++) {
        flash_cs_lo();
        spi_xfer(&cmd, 1, &status, 1);
        flash_cs_hi();
        if (!(status & 0x01)) return; /* WIP bit clear */
    }
}

static void flash_write_enable(void) {
    uint8_t cmd = CMD_WRITE_ENABLE;
    flash_cs_lo();
    spi_xfer(&cmd, 1, 0, 0);
    flash_cs_hi();
}

static void flash_read(uint32_t addr, uint8_t *buf, uint32_t len) {
    uint8_t cmd[4] = { CMD_READ_DATA, addr >> 16, (addr >> 8) & 0xFF, addr & 0xFF };
    flash_cs_lo();
    spi_xfer(cmd, 4, buf, len);
    flash_cs_hi();
}

static void flash_erase_sector(uint32_t addr) {
    flash_write_enable();
    uint8_t cmd[4] = { CMD_SECTOR_ERASE, addr >> 16, (addr >> 8) & 0xFF, addr & 0xFF };
    flash_cs_lo();
    spi_xfer(cmd, 4, 0, 0);
    flash_cs_hi();
    flash_wait_busy();
}

static void flash_page_program(uint32_t addr, const uint8_t *data, uint32_t len) {
    flash_write_enable();
    uint8_t cmd[4] = { CMD_PAGE_PROGRAM, addr >> 16, (addr >> 8) & 0xFF, addr & 0xFF };
    flash_cs_lo();
    /* Send command then data in two transfers (same CS assert) */
    spi_xfer(cmd, 4, 0, 0);
    spi_xfer(data, len, 0, 0);
    flash_cs_hi();
    flash_wait_busy();
}

/* External API */
extern void gpio_backlight_set(uint8_t level);
extern void watchface_set_face(uint8_t id);
extern uint8_t watchface_get_face(void);

static uint8_t saved_brightness = 2;

void flash_init(void) {
    /* Nothing needed — flash is ready after power-on */
}

void flash_load_settings(void) {
    settings_t s;
    flash_spi_setup();
    flash_read(SETTINGS_ADDR, (uint8_t *)&s, sizeof(s));
    flash_spi_teardown();

    if (s.magic == SETTINGS_MAGIC) {
        if (s.brightness <= 3) {
            saved_brightness = s.brightness;
            gpio_backlight_set(s.brightness);
        }
        watchface_set_face(s.watchface_id);
    }
}

void flash_save_settings(void) {
    settings_t s;
    s.magic = SETTINGS_MAGIC;
    s.brightness = saved_brightness;
    s.watchface_id = watchface_get_face();
    for (int i = 0; i < 26; i++) s.reserved[i] = 0xFF;

    flash_spi_setup();
    flash_erase_sector(SETTINGS_ADDR);
    flash_page_program(SETTINGS_ADDR, (const uint8_t *)&s, sizeof(s));
    flash_spi_teardown();
}

void flash_set_brightness(uint8_t level) {
    saved_brightness = level;
}

uint8_t flash_get_brightness(void) {
    return saved_brightness;
}
