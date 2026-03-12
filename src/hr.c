#include "nrf52.h"
#include <stdint.h>

#define HRS3300_ADDR    0x44
#define REG_ID          0x00
#define REG_ENABLE      0x01
#define REG_PPG_DATA_M  0x09
#define REG_PPG_DATA_H  0x0A
#define REG_PPG_DATA_L  0x0F

extern int i2c_write(uint8_t addr, const uint8_t *data, uint32_t len);
extern int i2c_write_read(uint8_t addr, const uint8_t *tx, uint32_t tx_len,
                          uint8_t *rx, uint32_t rx_len);

static uint8_t hr_enabled;
static uint32_t ppg_value;
static uint8_t hr_bpm;

/* Simple peak detection for BPM estimation */
static uint32_t ppg_history[8];
static uint8_t ppg_idx;
static uint32_t ppg_peak_count;
static uint32_t ppg_sample_count;

void hr_init(void) {
    hr_enabled = 0;
    hr_bpm = 0;
    ppg_idx = 0;
    ppg_peak_count = 0;
    ppg_sample_count = 0;
}

void hr_enable(void) {
    uint8_t cmd[] = { REG_ENABLE, 0xD0 }; /* HEN=1, HWT=01, PDRIVE=01 */
    i2c_write(HRS3300_ADDR, cmd, 2);
    hr_enabled = 1;
}

void hr_disable(void) {
    uint8_t cmd[] = { REG_ENABLE, 0x00 };
    i2c_write(HRS3300_ADDR, cmd, 2);
    hr_enabled = 0;
}

void hr_sample(void) {
    if (!hr_enabled) return;

    /* Read PPG registers */
    uint8_t reg;
    uint8_t m = 0, h = 0, l = 0;

    reg = REG_PPG_DATA_M;
    i2c_write_read(HRS3300_ADDR, &reg, 1, &m, 1);
    reg = REG_PPG_DATA_H;
    i2c_write_read(HRS3300_ADDR, &reg, 1, &h, 1);
    reg = REG_PPG_DATA_L;
    i2c_write_read(HRS3300_ADDR, &reg, 1, &l, 1);

    ppg_value = ((uint32_t)m << 8) | ((h & 0x0F) << 4) | (l & 0x0F) |
                (((uint32_t)(l >> 4) & 0x03) << 16);

    /* Crude peak detection: track if current > previous and previous < before that */
    ppg_history[ppg_idx & 7] = ppg_value;
    ppg_sample_count++;

    if (ppg_sample_count >= 3) {
        uint32_t prev = ppg_history[(ppg_idx - 1) & 7];
        uint32_t prev2 = ppg_history[(ppg_idx - 2) & 7];
        if (prev > prev2 && prev > ppg_value)
            ppg_peak_count++;
    }
    ppg_idx++;

    /* Estimate BPM every 100 samples (at 25 Hz = 4 seconds) */
    if (ppg_sample_count >= 100) {
        hr_bpm = (ppg_peak_count * 60 * 25) / ppg_sample_count;
        ppg_peak_count = 0;
        ppg_sample_count = 0;
    }
}

uint8_t hr_get_bpm(void) {
    return hr_bpm;
}

uint32_t hr_get_ppg(void) {
    return ppg_value;
}

uint8_t hr_is_enabled(void) {
    return hr_enabled;
}
