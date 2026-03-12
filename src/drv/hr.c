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

#define HR_TARGET_PEAKS  5   /* Measure 5 beats, then sleep */
#define HR_PAUSE_SEC    60   /* Seconds between measurements */
#define HR_TIMEOUT_SEC  30   /* Give up if no 5 peaks within this */

static uint8_t hr_enabled;
static uint32_t ppg_value;
static uint8_t hr_bpm;
static uint8_t hr_continuous; /* Force sensor on (HR View active) */

/* Duty-cycle state */
enum hr_state { HR_SLEEPING, HR_MEASURING };
static enum hr_state state;
static uint8_t pause_countdown;  /* seconds until next measurement */

/* Peak detection */
static uint32_t ppg_prev, ppg_prev2;
static uint16_t ppg_samples;      /* distinct samples in current measurement */
static uint8_t peak_count;
static uint16_t first_peak_sample;
static uint16_t last_peak_sample;
static uint16_t prev_peak_sample;  /* for R-R interval calculation */
static uint8_t measure_seconds;

/* PPG ring buffer for visualization (256 entries, uint8_t index wraps) */
#define PPG_RING_SIZE 256
static uint32_t ppg_ring[PPG_RING_SIZE];
static uint8_t ppg_ring_idx;

/* R-R intervals in samples at 25Hz */
#define RR_BUF_SIZE 64
static uint16_t rr_buf[RR_BUF_SIZE];
static uint8_t rr_write;
static uint8_t rr_count;

/* BPM history (one per measurement cycle) */
#define BPM_HIST_SIZE 240
static uint8_t bpm_hist[BPM_HIST_SIZE];
static uint8_t bpm_hist_write;
static uint8_t bpm_hist_count;

static void sensor_on(void) {
    uint8_t cmd[] = { REG_ENABLE, 0xD0 }; /* HEN=1, HWT=01, PDRIVE=01 */
    i2c_write(HRS3300_ADDR, cmd, 2);
    hr_enabled = 1;
}

static void sensor_off(void) {
    uint8_t cmd[] = { REG_ENABLE, 0x00 };
    i2c_write(HRS3300_ADDR, cmd, 2);
    hr_enabled = 0;
}

static void start_measurement(void) {
    state = HR_MEASURING;
    ppg_prev = 0;
    ppg_prev2 = 0;
    ppg_samples = 0;
    peak_count = 0;
    prev_peak_sample = 0;
    measure_seconds = 0;
    sensor_on();
}

void hr_init(void) {
    hr_bpm = 0;
    ppg_value = 0;
    ppg_ring_idx = 0;
    rr_write = 0;
    rr_count = 0;
    bpm_hist_write = 0;
    bpm_hist_count = 0;
    pause_countdown = 0;
    start_measurement();
}

/* Called at 25Hz via RTC COMPARE[1] */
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

    /* Store in ring buffer */
    ppg_ring[ppg_ring_idx++] = v; /* uint8_t wraps at 256 */

    /* Peak detection: prev > both neighbors */
    if (ppg_samples >= 3 && ppg_prev > ppg_prev2 && ppg_prev > v) {
        peak_count++;
        uint16_t peak_at = ppg_samples - 1; /* prev was the peak */

        if (peak_count == 1)
            first_peak_sample = peak_at;

        /* R-R interval (from 2nd peak onward) */
        if (peak_count > 1) {
            uint16_t rr = peak_at - prev_peak_sample;
            rr_buf[rr_write & (RR_BUF_SIZE - 1)] = rr;
            rr_write++;
            if (rr_count < RR_BUF_SIZE) rr_count++;
        }
        prev_peak_sample = peak_at;
        last_peak_sample = peak_at;

        if (peak_count >= HR_TARGET_PEAKS) {
            uint16_t span = last_peak_sample - first_peak_sample;
            if (span > 0)
                hr_bpm = (uint8_t)(((uint32_t)(peak_count - 1) * 60 * 25) / span);

            /* Store in BPM history */
            bpm_hist[bpm_hist_write % BPM_HIST_SIZE] = hr_bpm;
            bpm_hist_write++;
            if (bpm_hist_count < BPM_HIST_SIZE) bpm_hist_count++;

            if (hr_continuous) {
                /* Restart immediately — keep sensor on, reset peak state */
                ppg_samples = 0;
                peak_count = 0;
                prev_peak_sample = 0;
            } else {
                sensor_off();
                state = HR_SLEEPING;
                pause_countdown = HR_PAUSE_SEC;
            }
        }
    }

    ppg_prev2 = ppg_prev;
    ppg_prev = v;
}

/* Called at 1Hz from RTC tick */
void hr_tick(void) {
    if (hr_continuous) {
        /* Keep sensor running, no timeout */
        if (!hr_enabled) start_measurement();
        return;
    }
    if (state == HR_SLEEPING) {
        if (pause_countdown > 0)
            pause_countdown--;
        if (pause_countdown == 0)
            start_measurement();
    } else {
        measure_seconds++;
        if (measure_seconds >= HR_TIMEOUT_SEC) {
            sensor_off();
            state = HR_SLEEPING;
            pause_countdown = HR_PAUSE_SEC;
        }
    }
}

uint8_t hr_get_bpm(void) { return hr_bpm; }
uint32_t hr_get_ppg(void) { return ppg_value; }
uint8_t hr_is_enabled(void) { return hr_enabled; }

void hr_set_continuous(uint8_t on) {
    hr_continuous = on;
    if (on && !hr_enabled) start_measurement();
}

/* Visualization accessors */
const uint32_t *hr_ppg_ring(void) { return ppg_ring; }
uint8_t hr_ppg_ring_idx(void) { return ppg_ring_idx; }
const uint16_t *hr_rr_buf(void) { return rr_buf; }
uint8_t hr_rr_count(void) { return rr_count; }
uint8_t hr_rr_write_idx(void) { return rr_write; }
const uint8_t *hr_bpm_hist(void) { return bpm_hist; }
uint8_t hr_bpm_hist_count(void) { return bpm_hist_count; }
uint8_t hr_bpm_hist_write_idx(void) { return bpm_hist_write; }
