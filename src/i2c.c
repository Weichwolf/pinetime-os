#include "nrf52.h"

/* Sensors use TWIM1 (TWIM0 shares with SPIM0) */
#define I2C_BASE TWIM1_BASE

void i2c_init(void) {
    /* Pin select */
    TWIM_PSEL_SCL(I2C_BASE) = PIN_TWI_SCL;
    TWIM_PSEL_SDA(I2C_BASE) = PIN_TWI_SDA;

    /* 400 kHz */
    TWIM_FREQUENCY(I2C_BASE) = TWIM_FREQ_400K;

    /* Enable */
    TWIM_ENABLE(I2C_BASE) = TWIM_ENABLE_ENABLED;
}

int i2c_write(uint8_t addr, const uint8_t *data, uint32_t len) {
    TWIM_ADDRESS(I2C_BASE) = addr;
    TWIM_TXD_PTR(I2C_BASE) = (uint32_t)data;
    TWIM_TXD_MAXCNT(I2C_BASE) = len;
    TWIM_RXD_MAXCNT(I2C_BASE) = 0;

    TWIM_EVENTS_STOPPED(I2C_BASE) = 0;
    TWIM_EVENTS_ERROR(I2C_BASE) = 0;
    TWIM_SHORTS(I2C_BASE) = (1 << 9); /* LASTTX_STOP */

    TWIM_TASKS_STARTTX(I2C_BASE) = 1;

    while (!TWIM_EVENTS_STOPPED(I2C_BASE) && !TWIM_EVENTS_ERROR(I2C_BASE))
        ;

    if (TWIM_EVENTS_ERROR(I2C_BASE)) {
        TWIM_ERRORSRC(I2C_BASE) = 0x7; /* Clear all */
        return -1;
    }
    return 0;
}

int i2c_read(uint8_t addr, uint8_t *data, uint32_t len) {
    TWIM_ADDRESS(I2C_BASE) = addr;
    TWIM_RXD_PTR(I2C_BASE) = (uint32_t)data;
    TWIM_RXD_MAXCNT(I2C_BASE) = len;
    TWIM_TXD_MAXCNT(I2C_BASE) = 0;

    TWIM_EVENTS_STOPPED(I2C_BASE) = 0;
    TWIM_EVENTS_ERROR(I2C_BASE) = 0;
    TWIM_SHORTS(I2C_BASE) = (1 << 12); /* LASTRX_STOP */

    TWIM_TASKS_STARTRX(I2C_BASE) = 1;

    while (!TWIM_EVENTS_STOPPED(I2C_BASE) && !TWIM_EVENTS_ERROR(I2C_BASE))
        ;

    if (TWIM_EVENTS_ERROR(I2C_BASE)) {
        TWIM_ERRORSRC(I2C_BASE) = 0x7;
        return -1;
    }
    return 0;
}

int i2c_write_read(uint8_t addr, const uint8_t *tx, uint32_t tx_len,
                   uint8_t *rx, uint32_t rx_len) {
    TWIM_ADDRESS(I2C_BASE) = addr;
    TWIM_TXD_PTR(I2C_BASE) = (uint32_t)tx;
    TWIM_TXD_MAXCNT(I2C_BASE) = tx_len;
    TWIM_RXD_PTR(I2C_BASE) = (uint32_t)rx;
    TWIM_RXD_MAXCNT(I2C_BASE) = rx_len;

    TWIM_EVENTS_STOPPED(I2C_BASE) = 0;
    TWIM_EVENTS_ERROR(I2C_BASE) = 0;
    TWIM_SHORTS(I2C_BASE) = (1 << 8) | (1 << 12); /* LASTTX_STARTRX | LASTRX_STOP */

    TWIM_TASKS_STARTTX(I2C_BASE) = 1;

    while (!TWIM_EVENTS_STOPPED(I2C_BASE) && !TWIM_EVENTS_ERROR(I2C_BASE))
        ;

    if (TWIM_EVENTS_ERROR(I2C_BASE)) {
        TWIM_ERRORSRC(I2C_BASE) = 0x7;
        return -1;
    }
    return 0;
}
