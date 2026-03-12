#include "nrf52.h"

/* Display uses SPIM0 */
#define SPI_BASE SPIM0_BASE

void spi_init(void) {
    /* Pin select */
    SPIM_PSEL_SCK(SPI_BASE)  = PIN_LCD_SCK;
    SPIM_PSEL_MOSI(SPI_BASE) = PIN_LCD_MOSI;
    SPIM_PSEL_MISO(SPI_BASE) = 0xFFFFFFFF; /* Not connected */

    /* 8 MHz, Mode 0 (CPOL=0, CPHA=0), MSB first */
    SPIM_FREQUENCY(SPI_BASE) = SPIM_FREQ_8M;
    SPIM_CONFIG(SPI_BASE) = 0;

    /* Enable */
    SPIM_ENABLE(SPI_BASE) = SPIM_ENABLE_ENABLED;
}

void spi_tx(const uint8_t *data, uint32_t len) {
    if (!len) return;

    SPIM_TXD_PTR(SPI_BASE) = (uint32_t)data;
    SPIM_TXD_MAXCNT(SPI_BASE) = len;
    SPIM_RXD_PTR(SPI_BASE) = 0;
    SPIM_RXD_MAXCNT(SPI_BASE) = 0;

    SPIM_EVENTS_END(SPI_BASE) = 0;
    SPIM_TASKS_START(SPI_BASE) = 1;

    while (!SPIM_EVENTS_END(SPI_BASE))
        ;
}

void spi_tx_dma(const uint8_t *data, uint32_t len) {
    /* Non-blocking DMA transfer — caller must wait for completion */
    if (!len) return;

    SPIM_TXD_PTR(SPI_BASE) = (uint32_t)data;
    SPIM_TXD_MAXCNT(SPI_BASE) = len;
    SPIM_RXD_PTR(SPI_BASE) = 0;
    SPIM_RXD_MAXCNT(SPI_BASE) = 0;

    SPIM_EVENTS_END(SPI_BASE) = 0;
    SPIM_TASKS_START(SPI_BASE) = 1;
}

int spi_dma_done(void) {
    return SPIM_EVENTS_END(SPI_BASE) != 0;
}

void spi_wait(void) {
    while (!SPIM_EVENTS_END(SPI_BASE))
        ;
}
