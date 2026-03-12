#include "nrf52.h"
#include <stdint.h>

#define BMA421_ADDR     0x18
#define REG_CHIP_ID     0x00
#define REG_STEP_COUNT  0x1E

extern int i2c_write_read(uint8_t addr, const uint8_t *tx, uint32_t tx_len,
                          uint8_t *rx, uint32_t rx_len);

static uint32_t step_count;

void accel_init(void) {
    uint8_t reg = REG_CHIP_ID;
    uint8_t id = 0;
    i2c_write_read(BMA421_ADDR, &reg, 1, &id, 1);
    /* id should be 0x11 */
    step_count = 0;
}

void accel_read_steps(void) {
    uint8_t reg = REG_STEP_COUNT;
    uint8_t data[4];
    if (i2c_write_read(BMA421_ADDR, &reg, 1, data, 4) == 0)
        step_count = data[0] | (data[1] << 8) | (data[2] << 16) | (data[3] << 24);
}

uint32_t accel_get_steps(void) {
    return step_count;
}
