#include "nrf52.h"

static int16_t adc_result;
static uint8_t battery_pct;

void battery_init(void) {
    SAADC_ENABLE = 1;
    SAADC_RESOLUTION = 2; /* 12-bit */
    SAADC_RESULT_PTR = (uint32_t)&adc_result;
    SAADC_RESULT_MAXCNT = 1;
}

void battery_sample(void) {
    SAADC_EVENTS_END = 0;
    SAADC_TASKS_START = 1;
    SAADC_TASKS_SAMPLE = 1;

    while (!SAADC_EVENTS_END)
        ;
    SAADC_TASKS_STOP = 1;

    /* Convert ADC reading to percentage.
       PineTime voltage divider: Vbat/2 to ADC.
       12-bit ADC with 0.6V reference, gain 1/6 → full scale 3.6V.
       Battery: 3.0V (empty) to 4.2V (full).
       ADC = Vbat * 2048 / 3.6 (approx) */
    int32_t mv = ((int32_t)adc_result * 3600) / 4096 * 2;
    if (mv < 3000) battery_pct = 0;
    else if (mv > 4200) battery_pct = 100;
    else battery_pct = (mv - 3000) * 100 / 1200;
}

uint8_t battery_percent(void) {
    return battery_pct;
}
