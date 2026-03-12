#include "nrf52.h"
#include <stdint.h>

#define BMA421_ADDR     0x18
#define REG_CHIP_ID     0x00
#define REG_INT_STATUS  0x1C
#define REG_STEP_COUNT  0x1E
#define REG_ACC_CONF    0x40
#define REG_ACC_RANGE   0x41
#define REG_INT1_IO     0x53
#define REG_INT1_MAP    0x56
#define REG_INT_MAP     0x58
#define REG_FEATURE_CFG 0x5E
#define REG_CMD         0x7E

extern int i2c_write_read(uint8_t addr, const uint8_t *tx, uint32_t tx_len,
                          uint8_t *rx, uint32_t rx_len);
extern int i2c_write(uint8_t addr, const uint8_t *data, uint32_t len);

static uint32_t step_count;
static uint8_t wrist_woke;

static void bma_write_reg(uint8_t reg, uint8_t val) {
    uint8_t buf[2] = { reg, val };
    i2c_write(BMA421_ADDR, buf, 2);
}

void accel_init(void) {
    uint8_t reg = REG_CHIP_ID;
    uint8_t id = 0;
    i2c_write_read(BMA421_ADDR, &reg, 1, &id, 1);
    step_count = 0;
    wrist_woke = 0;

    /* Enable accelerometer: ODR=50Hz, bandwidth=normal, perf_mode=averaging */
    bma_write_reg(REG_ACC_CONF, 0xA8); /* odr=50Hz, bwp=normal, filter_perf=1 */
    bma_write_reg(REG_ACC_RANGE, 0x02); /* ±4g */

    /* Enable wrist gesture + step counter features */
    /* INT1: push-pull, active high */
    bma_write_reg(REG_INT1_IO, 0x0A); /* output_en=1, active_high, push-pull */

    /* Map wrist gesture interrupt to INT1 */
    bma_write_reg(REG_INT_MAP, 0x01); /* wrist_gesture → INT1 */

    /* Setup GPIOTE channel 1 for accel IRQ on pin 8 (rising edge) */
    GPIOTE_CONFIG(1) = GPIOTE_MODE_EVENT | (PIN_ACCEL_IRQ << 8) | GPIOTE_POLARITY_LOTOHI;
    GPIOTE_INTENSET = (1 << 1); /* Channel 1 */
    /* GPIOTE IRQ already enabled by touch_init */

    /* Power on accel */
    bma_write_reg(REG_CMD, 0x11); /* ACC enable */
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

uint8_t accel_wrist_woke(void) {
    uint8_t w = wrist_woke;
    wrist_woke = 0;
    return w;
}

void accel_set_wrist_wake(void) {
    wrist_woke = 1;
}
