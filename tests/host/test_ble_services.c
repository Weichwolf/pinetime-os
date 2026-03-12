#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>

/* Stubs */
static uint32_t mock_time = 1773316800;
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
uint8_t hr_get_bpm(void) { return 72; }

/* Notification stub */
static char last_notification[64];
void notify_push(const char *text) {
    int i = 0;
    while (text[i] && i < 63) { last_notification[i] = text[i]; i++; }
    last_notification[i] = 0;
}

/* Music stubs */
static char last_track[48];
static char last_artist[48];
static uint8_t last_playing;
void music_set_track(const char *name) {
    int i = 0;
    while (name[i] && i < 47) { last_track[i] = name[i]; i++; }
    last_track[i] = 0;
}
void music_set_artist(const char *name) {
    int i = 0;
    while (name[i] && i < 47) { last_artist[i] = name[i]; i++; }
    last_artist[i] = 0;
}
void music_set_playing(uint8_t state) { last_playing = state; }
void ui_mark_dirty(void) { }

#ifndef TEST_HOST
#define TEST_HOST
#endif
#include "../../src/ble/ble_services.c"

static void test_mtu_exchange(void) {
    ble_services_init();
    uint8_t req[] = { 0x02, 185, 0 };
    uint8_t resp[64];
    uint16_t resp_len = 0;
    ble_services_handle_att(req, 3, resp, &resp_len);
    assert(resp_len == 3);
    assert(resp[0] == 0x03);
    assert((resp[1] | (resp[2] << 8)) == 33);
}

static void test_discover_services(void) {
    ble_services_init();
    uint8_t req[] = { 0x10, 0x01, 0x00, 0xFF, 0xFF, 0x00, 0x28 };
    uint8_t resp[64];
    uint16_t resp_len = 0;
    ble_services_handle_att(req, 7, resp, &resp_len);
    assert(resp[0] == 0x11);
    assert(resp[1] == 6); /* 16-bit UUID entries first */
    /* First: GAP 0x1800 */
    assert((resp[6] | (resp[7] << 8)) == 0x1800);
}

static void test_read_device_name(void) {
    ble_services_init();
    uint8_t req[] = { 0x0A, 0x03, 0x00 };
    uint8_t resp[64];
    uint16_t resp_len = 0;
    ble_services_handle_att(req, 3, resp, &resp_len);
    assert(resp_len == 9);
    assert(resp[0] == 0x0B);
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
    assert(resp[1] == 75);
}

static void test_read_cts(void) {
    ble_services_init();
    uint8_t req[] = { 0x0A, 0x15, 0x00 };
    uint8_t resp[64];
    uint16_t resp_len = 0;
    ble_services_handle_att(req, 3, resp, &resp_len);
    assert(resp_len == 11);
    assert(resp[0] == 0x0B);
    assert((resp[1] | (resp[2] << 8)) == 2026);
    assert(resp[3] == 3);
    assert(resp[4] == 12);
    assert(resp[5] == 12);
}

static void test_write_cts(void) {
    ble_services_init();
    uint8_t req[] = {
        0x12, 0x15, 0x00,
        0xEA, 0x07, 3, 12, 15, 30, 45, 4, 0, 0
    };
    uint8_t resp[64];
    uint16_t resp_len = 0;
    ble_services_handle_att(req, sizeof(req), resp, &resp_len);
    assert(resp[0] == 0x13);

    /* Read back */
    uint8_t rreq[] = { 0x0A, 0x15, 0x00 };
    resp_len = 0;
    ble_services_handle_att(rreq, 3, resp, &resp_len);
    assert(resp[5] == 15); assert(resp[6] == 30); assert(resp[7] == 45);
}

static void test_ans_write(void) {
    ble_services_init();
    /* Write ANS New Alert: category 0, 1 alert, "Hello" */
    uint8_t req[] = { 0x12, 0x19, 0x00, 0x00, 0x01, 'H', 'e', 'l', 'l', 'o' };
    uint8_t resp[64];
    uint16_t resp_len = 0;
    ble_services_handle_att(req, sizeof(req), resp, &resp_len);
    assert(resp[0] == 0x13);
    assert(strcmp(last_notification, "Hello") == 0);
}

static void test_music_write(void) {
    ble_services_init();
    /* Write track name to handle 0x1D */
    uint8_t req1[] = { 0x12, 0x1D, 0x00, 'S', 'o', 'n', 'g' };
    uint8_t resp[64];
    uint16_t resp_len = 0;
    ble_services_handle_att(req1, sizeof(req1), resp, &resp_len);
    assert(resp[0] == 0x13);
    assert(strcmp(last_track, "Song") == 0);

    /* Write artist to handle 0x1F */
    uint8_t req2[] = { 0x12, 0x1F, 0x00, 'A', 'r', 't' };
    resp_len = 0;
    ble_services_handle_att(req2, sizeof(req2), resp, &resp_len);
    assert(strcmp(last_artist, "Art") == 0);

    /* Write status to handle 0x21 */
    uint8_t req3[] = { 0x12, 0x21, 0x00, 0x01 };
    resp_len = 0;
    ble_services_handle_att(req3, sizeof(req3), resp, &resp_len);
    assert(last_playing == 1);
}

static void test_read_hr(void) {
    ble_services_init();
    uint8_t req[] = { 0x0A, 0x25, 0x00 };
    uint8_t resp[64];
    uint16_t resp_len = 0;
    ble_services_handle_att(req, 3, resp, &resp_len);
    assert(resp_len == 3);
    assert(resp[0] == 0x0B);
    assert(resp[1] == 0); /* Flags: 8-bit HR */
    assert(resp[2] == 72); /* BPM from stub */
}

static void test_read_not_found(void) {
    ble_services_init();
    uint8_t req[] = { 0x0A, 0xFF, 0x00 };
    uint8_t resp[64];
    uint16_t resp_len = 0;
    ble_services_handle_att(req, 3, resp, &resp_len);
    assert(resp[0] == 0x01);
    assert(resp[4] == 0x0A);
}

static void test_find_info(void) {
    ble_services_init();
    uint8_t req[] = { 0x04, 0x01, 0x00, 0x05, 0x00 };
    uint8_t resp[64];
    uint16_t resp_len = 0;
    ble_services_handle_att(req, 5, resp, &resp_len);
    assert(resp[0] == 0x05);
    assert(resp[1] == 0x01);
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
    test_ans_write();
    test_music_write();
    test_read_hr();
    test_read_not_found();
    test_find_info();
    printf("ble_services: all tests passed\n");
    return 0;
}
