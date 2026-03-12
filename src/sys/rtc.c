#include "nrf52.h"

/* Time state */
static volatile uint32_t unix_time;  /* Seconds since epoch */
static volatile uint8_t tick_flag;   /* Set by RTC IRQ */

void rtc_init(void) {
    /* RTC1 at 32768 Hz / (PRESCALER+1) = 4096 Hz with PRESCALER=7 */
    /* COMPARE[0]=4096 with SHORTS COMPARE0_CLEAR → 1 Hz interrupt */
    /* COMPARE[1]=164 (~25Hz) for HR sampling, manually re-armed */
    RTC_PRESCALER(RTC1_BASE) = 7;
    RTC_CC(RTC1_BASE, 0) = 4096;
    RTC_CC(RTC1_BASE, 1) = 164;   /* 4096/25 ≈ 164 ticks = 25Hz */
    RTC_SHORTS(RTC1_BASE) = 1;    /* COMPARE0_CLEAR */

    /* Enable COMPARE[0] + COMPARE[1] events and interrupts */
    RTC_EVTENSET(RTC1_BASE) = RTC_INT_COMPARE(0) | RTC_INT_COMPARE(1);
    RTC_INTENSET(RTC1_BASE) = RTC_INT_COMPARE(0) | RTC_INT_COMPARE(1);

    /* Enable RTC1 IRQ in NVIC */
    NVIC_ISER(0) = (1 << IRQ_RTC1);

    /* Start RTC1 */
    RTC_TASKS_START(RTC1_BASE) = 1;

    /* Default time: 2026-03-12 12:00:00 UTC */
    unix_time = 1773316800;
}

void rtc_set_time(uint32_t epoch) {
    unix_time = epoch;
}

uint32_t rtc_get_time(void) {
    return unix_time;
}

uint8_t rtc_tick_pending(void) {
    uint8_t f = tick_flag;
    tick_flag = 0;
    return f;
}

/* Called from event loop on tick */
void rtc_tick(void) {
    unix_time++;
}

/* Decompose epoch into date/time components */
void rtc_decompose(uint32_t epoch, uint8_t *hour, uint8_t *min, uint8_t *sec,
                   uint16_t *year, uint8_t *month, uint8_t *day, uint8_t *weekday) {
    uint32_t t = epoch;
    *sec = t % 60; t /= 60;
    *min = t % 60; t /= 60;
    *hour = t % 24; t /= 24;

    /* Days since epoch (1970-01-01 was Thursday = weekday 4) */
    *weekday = (t + 4) % 7; /* 0=Sun, 1=Mon, ... 6=Sat */

    /* Year calculation */
    uint32_t days = t;
    uint16_t y = 1970;
    while (1) {
        uint16_t ydays = 365;
        if ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0) ydays = 366;
        if (days < ydays) break;
        days -= ydays;
        y++;
    }
    *year = y;

    /* Month calculation */
    static const uint8_t mdays[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    uint8_t leap = ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0) ? 1 : 0;
    uint8_t m = 0;
    while (m < 11) {
        uint8_t d = mdays[m] + (m == 1 ? leap : 0);
        if (days < d) break;
        days -= d;
        m++;
    }
    *month = m + 1;
    *day = days + 1;
}

/* HR sampling at 25Hz — called directly from IRQ for jitter-free timing */
extern void hr_sample(void);

/* RTC1 IRQ handler */
void RTC1_IRQHandler(void) {
    if (RTC_EVENTS_COMPARE(RTC1_BASE, 0)) {
        RTC_EVENTS_COMPARE(RTC1_BASE, 0) = 0;
        tick_flag = 1;
        __SEV();
    }
    if (RTC_EVENTS_COMPARE(RTC1_BASE, 1)) {
        RTC_EVENTS_COMPARE(RTC1_BASE, 1) = 0;
        /* Re-arm: next COMPARE[1] = current counter + 164 (mod 4096) */
        uint32_t cnt = RTC_COUNTER(RTC1_BASE);
        RTC_CC(RTC1_BASE, 1) = (cnt + 164) & 0xFFF; /* 12-bit counter wraps at 4096 */
        hr_sample(); /* Sample PPG directly in IRQ — deterministic timing */
    }
}
