#include <assert.h>
#include <stdio.h>
#include <stdint.h>

/* Stubs for nrf52.h hardware registers */
#ifndef TEST_HOST
#define TEST_HOST
#endif
static volatile uint32_t dummy_reg;
#define REG(base, off) dummy_reg

/* Pull in rtc_decompose only */
#include <string.h>

/* Copy decompose logic directly to avoid pulling in IRQ code */
static void rtc_decompose(uint32_t epoch, uint8_t *hour, uint8_t *min, uint8_t *sec,
                   uint16_t *year, uint8_t *month, uint8_t *day, uint8_t *weekday) {
    uint32_t t = epoch;
    *sec = t % 60; t /= 60;
    *min = t % 60; t /= 60;
    *hour = t % 24; t /= 24;
    *weekday = (t + 4) % 7;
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

static void test_epoch_zero(void) {
    uint8_t h, m, s, wd, mo, d;
    uint16_t y;
    rtc_decompose(0, &h, &m, &s, &y, &mo, &d, &wd);
    assert(y == 1970 && mo == 1 && d == 1);
    assert(h == 0 && m == 0 && s == 0);
    assert(wd == 4); /* Thursday */
}

static void test_known_date(void) {
    /* 2026-03-12 12:00:00 UTC = Thu */
    uint8_t h, m, s, wd, mo, d;
    uint16_t y;
    rtc_decompose(1773316800, &h, &m, &s, &y, &mo, &d, &wd);
    assert(y == 2026);
    assert(mo == 3);
    assert(d == 12);
    assert(h == 12);
    assert(m == 0);
    assert(s == 0);
    assert(wd == 4); /* Thursday */
}

static void test_leap_year(void) {
    /* 2024-02-29 00:00:00 UTC */
    uint8_t h, m, s, wd, mo, d;
    uint16_t y;
    rtc_decompose(1709164800, &h, &m, &s, &y, &mo, &d, &wd);
    assert(y == 2024);
    assert(mo == 2);
    assert(d == 29);
}

static void test_end_of_year(void) {
    /* 2025-12-31 23:59:59 */
    uint8_t h, m, s, wd, mo, d;
    uint16_t y;
    rtc_decompose(1767225599, &h, &m, &s, &y, &mo, &d, &wd);
    assert(y == 2025);
    assert(mo == 12);
    assert(d == 31);
    assert(h == 23);
    assert(m == 59);
    assert(s == 59);
}

int main(void) {
    test_epoch_zero();
    test_known_date();
    test_leap_year();
    test_end_of_year();
    printf("rtc: all tests passed\n");
    return 0;
}
