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

/* Peak detection state */
static uint32_t ppg_prev, ppg_prev2;
static uint32_t ppg_peak_count;
static uint8_t ppg_samples;   /* distinct samples since last */
static uint8_t hr_elapsed_sec;

void hr_init(void) {
    hr_bpm = 0;
    ppg_prev = 0;
    ppg_prev2 = 0;
    ppg_peak_count = 0;
    ppg_samples = 0;
    hr_elapsed_sec = 0;
    /* Enable sensor immediately — HR runs continuously in background */
    uint8_t cmd[] = { REG_ENABLE, 0xD0 }; /* HEN=1, HWT=01, PDRIVE=01 */
    i2c_write(HRS3300_ADDR, cmd, 2);
    hr_enabled = 1;
}

/* Called from main loop — deduplicates reads, only processes new HRS3300 samples */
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

    uint32_t v = ((uint32_t)m << 8) | ((h & 0x0F) << 4) | (l & 0x0F) |
                 (((uint32_t)(l >> 4) & 0x03) << 16);

    if (v == ppg_value) return; /* Same HRS3300 sample, skip */
    ppg_value = v;
    ppg_samples++;

    /* Peak detection: prev > both neighbors */
    if (ppg_samples >= 3 && ppg_prev > ppg_prev2 && ppg_prev > v)
        ppg_peak_count++;

    ppg_prev2 = ppg_prev;
    ppg_prev = v;
}

/* Called at 1Hz from RTC tick — computes BPM from time-based window */
void hr_tick(void) {
    hr_elapsed_sec++;
    if (hr_elapsed_sec >= 15) { /* 15-second window */
        if (ppg_peak_count > 0)
            hr_bpm = (ppg_peak_count * 60) / hr_elapsed_sec;
        else
            hr_bpm = 0;
        ppg_peak_count = 0;
        ppg_samples = 0;
        hr_elapsed_sec = 0;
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
