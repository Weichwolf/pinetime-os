#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>

/* Stubs for external dependencies */
static uint32_t mock_time = 1773316800; /* 2026-03-12 12:00:00 */
void rtc_set_time(uint32_t epoch) { mock_time = epoch; }
uint32_t rtc_get_time(void) { return mock_time; }

void rtc_decompose(uint32_t epoch, uint8_t *hour, uint8_t *min, uint8_t *sec,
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

uint8_t battery_percent(void) { return 75; }

/* Include the source directly for host testing */
#ifndef TEST_HOST
#define TEST_HOST
#endif
#include "../../src/ble_services.c"

static void test_mtu_exchange(void) {
    ble_services_init();
    uint8_t req[] = { 0x02, 185, 0 }; /* MTU REQ with client MTU=185 */
    uint8_t resp[64];
    uint16_t resp_len = 0;

    ble_services_handle_att(req, 3, resp, &resp_len);
    assert(resp_len == 3);
    assert(resp[0] == 0x03); /* MTU RSP */
    uint16_t mtu = resp[1] | (resp[2] << 8);
    assert(mtu == 64); /* Our max */
}

static void test_discover_services(void) {
    ble_services_init();
    /* Read By Group Type: start=0x0001, end=0xFFFF, uuid=0x2800 (Primary Service) */
    uint8_t req[] = { 0x10, 0x01, 0x00, 0xFF, 0xFF, 0x00, 0x28 };
    uint8_t resp[64];
    uint16_t resp_len = 0;

    ble_services_handle_att(req, 7, resp, &resp_len);
    assert(resp_len > 2);
    assert(resp[0] == 0x11); /* Read By Group Type RSP */
    assert(resp[1] == 6);    /* Entry length */

    /* First service should be GAP (0x1800) at handle 0x01 */
    uint16_t handle = resp[2] | (resp[3] << 8);
    uint16_t end_group = resp[4] | (resp[5] << 8);
    uint16_t uuid = resp[6] | (resp[7] << 8);
    assert(handle == 0x01);
    assert(end_group == 0x05);
    assert(uuid == 0x1800);
}

static void test_read_device_name(void) {
    ble_services_init();
    /* Read Request: handle 0x03 (device name) */
    uint8_t req[] = { 0x0A, 0x03, 0x00 };
    uint8_t resp[64];
    uint16_t resp_len = 0;

    ble_services_handle_att(req, 3, resp, &resp_len);
    assert(resp_len == 9); /* 1 opcode + 8 "PineTime" */
    assert(resp[0] == 0x0B); /* Read RSP */
    assert(memcmp(&resp[1], "PineTime", 8) == 0);
}

static void test_read_battery_level(void) {
    ble_services_init();
    uint8_t req[] = { 0x0A, 0x11, 0x00 };
    uint8_t resp[64];
    uint16_t resp_len = 0;

    ble_services_handle_att(req, 3, resp, &resp_len);
    assert(resp_len == 2);
    assert(resp[0] == 0x0B);
    assert(resp[1] == 75); /* Mock battery */
}

static void test_read_cts(void) {
    ble_services_init();
    uint8_t req[] = { 0x0A, 0x15, 0x00 };
    uint8_t resp[64];
    uint16_t resp_len = 0;

    ble_services_handle_att(req, 3, resp, &resp_len);
    assert(resp_len == 11); /* 1 + 10 bytes CTS */
    assert(resp[0] == 0x0B);
    /* Year 2026 LE = 0xEA, 0x07 */
    uint16_t year = resp[1] | (resp[2] << 8);
    assert(year == 2026);
    assert(resp[3] == 3);  /* March */
    assert(resp[4] == 12); /* 12th */
    assert(resp[5] == 12); /* Hour */
    assert(resp[6] == 0);  /* Min */
    assert(resp[7] == 0);  /* Sec */
}

static void test_write_cts(void) {
    ble_services_init();
    /* Write CTS: 2026-03-12 15:30:45 */
    uint8_t req[] = {
        0x12, 0x15, 0x00,           /* Write to handle 0x15 */
        0xEA, 0x07,                 /* Year 2026 */
        3, 12, 15, 30, 45, 4, 0, 0 /* Month, Day, Hour, Min, Sec, Weekday, Frac, Adj */
    };
    uint8_t resp[64];
    uint16_t resp_len = 0;

    ble_services_handle_att(req, sizeof(req), resp, &resp_len);
    assert(resp_len == 1);
    assert(resp[0] == 0x13); /* Write RSP */

    /* Verify time was set */
    /* Verify by reading back */
    uint8_t rreq[] = { 0x0A, 0x15, 0x00 };
    resp_len = 0;
    ble_services_handle_att(rreq, 3, resp, &resp_len);
    assert(resp[5] == 15); /* Hour */
    assert(resp[6] == 30); /* Min */
    assert(resp[7] == 45); /* Sec */
}

static void test_read_not_found(void) {
    ble_services_init();
    uint8_t req[] = { 0x0A, 0xFF, 0x00 }; /* Invalid handle */
    uint8_t resp[64];
    uint16_t resp_len = 0;

    ble_services_handle_att(req, 3, resp, &resp_len);
    assert(resp_len == 5);
    assert(resp[0] == 0x01); /* Error RSP */
    assert(resp[4] == 0x0A); /* Attribute Not Found */
}

static void test_find_info(void) {
    ble_services_init();
    /* Find Information: handles 0x01-0x05 */
    uint8_t req[] = { 0x04, 0x01, 0x00, 0x05, 0x00 };
    uint8_t resp[64];
    uint16_t resp_len = 0;

    ble_services_handle_att(req, 5, resp, &resp_len);
    assert(resp_len >= 6);
    assert(resp[0] == 0x05); /* Find Info RSP */
    assert(resp[1] == 0x01); /* Format: 16-bit UUIDs */
    /* First: handle 0x01, uuid 0x2800 */
    assert(resp[2] == 0x01 && resp[3] == 0x00);
    assert(resp[4] == 0x00 && resp[5] == 0x28);
}

int main(void) {
    test_mtu_exchange();
    test_discover_services();
    test_read_device_name();
    test_read_battery_level();
    test_read_cts();
    test_write_cts();
    test_read_not_found();
    test_find_info();
    printf("ble_services: all tests passed\n");
    return 0;
}
