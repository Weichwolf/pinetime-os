#include <stdint.h>

/* RTC API for CTS */
extern void rtc_set_time(uint32_t epoch);
extern uint32_t rtc_get_time(void);
extern void rtc_decompose(uint32_t epoch, uint8_t *hour, uint8_t *min, uint8_t *sec,
                           uint16_t *year, uint8_t *month, uint8_t *day, uint8_t *weekday);

/* Battery */
extern uint8_t battery_percent(void);

#ifndef TEST_HOST
extern void *memcpy(void *dst, const void *src, uint32_t n);
#else
#include <string.h>
#endif

/* --- ATT opcodes --- */
#define ATT_ERROR_RSP           0x01
#define ATT_MTU_REQ             0x02
#define ATT_MTU_RSP             0x03
#define ATT_FIND_INFO_REQ       0x04
#define ATT_FIND_INFO_RSP       0x05
#define ATT_READ_BY_GROUP_REQ   0x10
#define ATT_READ_BY_GROUP_RSP   0x11
#define ATT_READ_BY_TYPE_REQ    0x08
#define ATT_READ_BY_TYPE_RSP    0x09
#define ATT_READ_REQ            0x0A
#define ATT_READ_RSP            0x0B
#define ATT_WRITE_REQ           0x12
#define ATT_WRITE_RSP           0x13

/* ATT errors */
#define ATT_ERR_ATTR_NOT_FOUND  0x0A
#define ATT_ERR_READ_NOT_PERMITTED 0x02
#define ATT_ERR_WRITE_NOT_PERMITTED 0x03

/* --- Attribute Table --- */
/* Each attribute: handle, uuid16, permissions, value pointer, value length */

#define PERM_READ   0x01
#define PERM_WRITE  0x02

/* UUIDs */
#define UUID_PRIMARY_SERVICE    0x2800
#define UUID_CHARACTERISTIC     0x2803
#define UUID_CCC_DESCRIPTOR     0x2902

#define UUID_GAP_SERVICE        0x1800
#define UUID_DEVICE_NAME        0x2A00
#define UUID_APPEARANCE         0x2A01

#define UUID_DIS_SERVICE        0x180A
#define UUID_MANUFACTURER_NAME  0x2A29
#define UUID_MODEL_NUMBER       0x2A24
#define UUID_FIRMWARE_REV       0x2A26

#define UUID_BATTERY_SERVICE    0x180F
#define UUID_BATTERY_LEVEL      0x2A19

#define UUID_CTS_SERVICE        0x1805
#define UUID_CURRENT_TIME       0x2A2B

/* Static values */
static const char dev_name[] = "PineTime";
static const uint8_t appearance[] = { 0xC1, 0x00 }; /* Watch */
static const char manufacturer[] = "PINE64";
static const char model[] = "PineTime";
static const char fw_rev[] = "0.1.0";

/* Battery level (read dynamically) */
static uint8_t bat_level;

/* CTS value buffer: ExactTime256 = 10 bytes */
static uint8_t cts_value[10];

/* CCC descriptors (notification enable/disable) */
static uint16_t bat_ccc;

/* Characteristic declaration values (properties byte + handle + uuid16) */
/* Properties: Read=0x02, Write=0x08, Notify=0x10 */
static const uint8_t char_decl_name[]   = { 0x02, 0x03, 0x00, 0x00, 0x2A };
static const uint8_t char_decl_appear[] = { 0x02, 0x05, 0x00, 0x01, 0x2A };
static const uint8_t char_decl_manuf[]  = { 0x02, 0x09, 0x00, 0x29, 0x2A };
static const uint8_t char_decl_model[]  = { 0x02, 0x0B, 0x00, 0x24, 0x2A };
static const uint8_t char_decl_fwrev[]  = { 0x02, 0x0D, 0x00, 0x26, 0x2A };
static const uint8_t char_decl_bat[]    = { 0x12, 0x11, 0x00, 0x19, 0x2A }; /* Read+Notify */
static const uint8_t char_decl_cts[]    = { 0x0A, 0x15, 0x00, 0x2B, 0x2A }; /* Read+Write */

typedef struct {
    uint16_t handle;
    uint16_t uuid16;
    uint8_t  perm;
    const void *value;
    uint8_t  val_len;
    uint16_t group_end; /* For primary service declarations: last handle in group */
} attr_t;

/* Attribute table — handles 0x01 to 0x16 */
static const attr_t attrs[] = {
    /* --- GAP Service (0x01-0x05) --- */
    { 0x01, UUID_PRIMARY_SERVICE, PERM_READ, (uint8_t[]){0x00, 0x18}, 2, 0x05 },
    { 0x02, UUID_CHARACTERISTIC,  PERM_READ, char_decl_name, 5, 0 },
    { 0x03, UUID_DEVICE_NAME,     PERM_READ, dev_name, 8, 0 },
    { 0x04, UUID_CHARACTERISTIC,  PERM_READ, char_decl_appear, 5, 0 },
    { 0x05, UUID_APPEARANCE,      PERM_READ, appearance, 2, 0 },

    /* --- DIS Service (0x08-0x0D) --- */
    { 0x08, UUID_PRIMARY_SERVICE, PERM_READ, (uint8_t[]){0x0A, 0x18}, 2, 0x0D },
    { 0x09, UUID_CHARACTERISTIC,  PERM_READ, char_decl_manuf, 5, 0 },
    { 0x0A, UUID_MANUFACTURER_NAME, PERM_READ, manufacturer, 6, 0 },
    { 0x0B, UUID_CHARACTERISTIC,  PERM_READ, char_decl_model, 5, 0 },
    { 0x0C, UUID_MODEL_NUMBER,    PERM_READ, model, 8, 0 },
    { 0x0D, UUID_CHARACTERISTIC,  PERM_READ, char_decl_fwrev, 5, 0 },
    { 0x0E, UUID_FIRMWARE_REV,    PERM_READ, fw_rev, 5, 0 },

    /* --- Battery Service (0x0F-0x12) --- */
    { 0x0F, UUID_PRIMARY_SERVICE, PERM_READ, (uint8_t[]){0x0F, 0x18}, 2, 0x12 },
    { 0x10, UUID_CHARACTERISTIC,  PERM_READ, char_decl_bat, 5, 0 },
    { 0x11, UUID_BATTERY_LEVEL,   PERM_READ, &bat_level, 1, 0 },
    { 0x12, UUID_CCC_DESCRIPTOR,  PERM_READ | PERM_WRITE, &bat_ccc, 2, 0 },

    /* --- CTS Service (0x13-0x16) --- */
    { 0x13, UUID_PRIMARY_SERVICE, PERM_READ, (uint8_t[]){0x05, 0x18}, 2, 0x16 },
    { 0x14, UUID_CHARACTERISTIC,  PERM_READ, char_decl_cts, 5, 0 },
    { 0x15, UUID_CURRENT_TIME,    PERM_READ | PERM_WRITE, cts_value, 10, 0 },
    { 0x16, UUID_CCC_DESCRIPTOR,  PERM_READ | PERM_WRITE, 0, 2, 0 },
};

#define ATTR_COUNT (sizeof(attrs) / sizeof(attrs[0]))

static const attr_t *find_attr(uint16_t handle) {
    for (int i = 0; i < (int)ATTR_COUNT; i++) {
        if (attrs[i].handle == handle) return &attrs[i];
    }
    return 0;
}

static uint16_t att_mtu = 23;

/* Convert CTS ExactTime256 to unix epoch */
static uint32_t cts_to_epoch(const uint8_t *cts) {
    uint16_t year = cts[0] | (cts[1] << 8);
    uint8_t month = cts[2];
    uint8_t day = cts[3];
    uint8_t hour = cts[4];
    uint8_t min = cts[5];
    uint8_t sec = cts[6];

    /* Days since 1970-01-01 */
    uint32_t days = 0;
    for (uint16_t y = 1970; y < year; y++) {
        days += 365;
        if ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0) days++;
    }
    static const uint16_t mdays[] = {0,31,59,90,120,151,181,212,243,273,304,334};
    if (month >= 1 && month <= 12) days += mdays[month - 1];
    if (month > 2 && ((year % 4 == 0 && year % 100 != 0) || year % 400 == 0)) days++;
    days += day - 1;

    return days * 86400u + hour * 3600u + min * 60u + sec;
}

/* Build CTS value from current RTC time */
static void build_cts_value(void) {
    uint32_t epoch = rtc_get_time();
    uint8_t hour, min, sec, month, day, weekday;
    uint16_t year;
    rtc_decompose(epoch, &hour, &min, &sec, &year, &month, &day, &weekday);

    cts_value[0] = year & 0xFF;
    cts_value[1] = year >> 8;
    cts_value[2] = month;
    cts_value[3] = day;
    cts_value[4] = hour;
    cts_value[5] = min;
    cts_value[6] = sec;
    cts_value[7] = weekday; /* Day of week: 0=Sun..6=Sat → BLE: 1=Mon..7=Sun */
    cts_value[8] = 0;       /* Fractions256 */
    cts_value[9] = 0;       /* Adjust reason */
}

static void put16(uint8_t *p, uint16_t v) {
    p[0] = v & 0xFF;
    p[1] = v >> 8;
}

void ble_services_init(void) {
    att_mtu = 23;
    bat_ccc = 0;
}

void ble_services_handle_att(const uint8_t *data, uint16_t len,
                              uint8_t *resp, uint16_t *resp_len) {
    *resp_len = 0;
    if (len < 1) return;

    uint8_t opcode = data[0];

    switch (opcode) {
    case ATT_MTU_REQ: {
        if (len < 3) break;
        uint16_t client_mtu = data[1] | (data[2] << 8);
        if (client_mtu < 23) client_mtu = 23;
        att_mtu = client_mtu < 64 ? client_mtu : 64; /* Our max is 64 (buffer size) */
        resp[0] = ATT_MTU_RSP;
        put16(&resp[1], att_mtu);
        *resp_len = 3;
        break;
    }

    case ATT_READ_BY_GROUP_REQ: {
        /* Find primary services in handle range */
        if (len < 7) break;
        uint16_t start = data[1] | (data[2] << 8);
        uint16_t end = data[3] | (data[4] << 8);
        uint16_t uuid = data[5] | (data[6] << 8);

        if (uuid != UUID_PRIMARY_SERVICE) {
            /* Error: attribute not found */
            resp[0] = ATT_ERROR_RSP;
            resp[1] = ATT_READ_BY_GROUP_REQ;
            put16(&resp[2], start);
            resp[4] = ATT_ERR_ATTR_NOT_FOUND;
            *resp_len = 5;
            break;
        }

        resp[0] = ATT_READ_BY_GROUP_RSP;
        resp[1] = 6; /* Length per entry: handle(2) + end_group(2) + uuid16(2) */
        uint16_t pos = 2;
        int found = 0;

        for (int i = 0; i < (int)ATTR_COUNT; i++) {
            if (attrs[i].handle < start || attrs[i].handle > end) continue;
            if (attrs[i].uuid16 != UUID_PRIMARY_SERVICE) continue;
            if (pos + 6 > att_mtu) break;

            put16(&resp[pos], attrs[i].handle);
            put16(&resp[pos + 2], attrs[i].group_end);
            memcpy(&resp[pos + 4], attrs[i].value, 2);
            pos += 6;
            found++;
        }

        if (found) {
            *resp_len = pos;
        } else {
            resp[0] = ATT_ERROR_RSP;
            resp[1] = ATT_READ_BY_GROUP_REQ;
            put16(&resp[2], start);
            resp[4] = ATT_ERR_ATTR_NOT_FOUND;
            *resp_len = 5;
        }
        break;
    }

    case ATT_READ_BY_TYPE_REQ: {
        if (len < 7) break;
        uint16_t start = data[1] | (data[2] << 8);
        uint16_t end = data[3] | (data[4] << 8);
        uint16_t uuid = data[5] | (data[6] << 8);

        resp[0] = ATT_READ_BY_TYPE_RSP;
        uint16_t pos = 2;
        int found = 0;
        uint8_t entry_len = 0;

        for (int i = 0; i < (int)ATTR_COUNT; i++) {
            if (attrs[i].handle < start || attrs[i].handle > end) continue;
            if (attrs[i].uuid16 != uuid) continue;

            uint8_t this_len = 2 + attrs[i].val_len;
            if (!found) {
                entry_len = this_len;
                resp[1] = entry_len;
            } else if (this_len != entry_len) {
                break; /* All entries must be same length */
            }
            if (pos + entry_len > att_mtu) break;

            put16(&resp[pos], attrs[i].handle);
            memcpy(&resp[pos + 2], attrs[i].value, attrs[i].val_len);
            pos += entry_len;
            found++;
        }

        if (found) {
            *resp_len = pos;
        } else {
            resp[0] = ATT_ERROR_RSP;
            resp[1] = ATT_READ_BY_TYPE_REQ;
            put16(&resp[2], start);
            resp[4] = ATT_ERR_ATTR_NOT_FOUND;
            *resp_len = 5;
        }
        break;
    }

    case ATT_FIND_INFO_REQ: {
        if (len < 5) break;
        uint16_t start = data[1] | (data[2] << 8);
        uint16_t end = data[3] | (data[4] << 8);

        resp[0] = ATT_FIND_INFO_RSP;
        resp[1] = 0x01; /* Format: 16-bit UUIDs */
        uint16_t pos = 2;
        int found = 0;

        for (int i = 0; i < (int)ATTR_COUNT; i++) {
            if (attrs[i].handle < start || attrs[i].handle > end) continue;
            if (pos + 4 > att_mtu) break;

            put16(&resp[pos], attrs[i].handle);
            put16(&resp[pos + 2], attrs[i].uuid16);
            pos += 4;
            found++;
        }

        if (found) {
            *resp_len = pos;
        } else {
            resp[0] = ATT_ERROR_RSP;
            resp[1] = ATT_FIND_INFO_REQ;
            put16(&resp[2], start);
            resp[4] = ATT_ERR_ATTR_NOT_FOUND;
            *resp_len = 5;
        }
        break;
    }

    case ATT_READ_REQ: {
        if (len < 3) break;
        uint16_t handle = data[1] | (data[2] << 8);
        const attr_t *a = find_attr(handle);

        if (!a) {
            resp[0] = ATT_ERROR_RSP;
            resp[1] = ATT_READ_REQ;
            put16(&resp[2], handle);
            resp[4] = ATT_ERR_ATTR_NOT_FOUND;
            *resp_len = 5;
            break;
        }

        if (!(a->perm & PERM_READ)) {
            resp[0] = ATT_ERROR_RSP;
            resp[1] = ATT_READ_REQ;
            put16(&resp[2], handle);
            resp[4] = ATT_ERR_READ_NOT_PERMITTED;
            *resp_len = 5;
            break;
        }

        /* Dynamic values */
        if (handle == 0x11) bat_level = battery_percent();
        if (handle == 0x15) build_cts_value();

        resp[0] = ATT_READ_RSP;
        uint8_t copy_len = a->val_len;
        if (1 + copy_len > att_mtu) copy_len = att_mtu - 1;
        if (a->value)
            memcpy(&resp[1], a->value, copy_len);
        *resp_len = 1 + copy_len;
        break;
    }

    case ATT_WRITE_REQ: {
        if (len < 3) break;
        uint16_t handle = data[1] | (data[2] << 8);
        const attr_t *a = find_attr(handle);

        if (!a) {
            resp[0] = ATT_ERROR_RSP;
            resp[1] = ATT_WRITE_REQ;
            put16(&resp[2], handle);
            resp[4] = ATT_ERR_ATTR_NOT_FOUND;
            *resp_len = 5;
            break;
        }

        if (!(a->perm & PERM_WRITE)) {
            resp[0] = ATT_ERROR_RSP;
            resp[1] = ATT_WRITE_REQ;
            put16(&resp[2], handle);
            resp[4] = ATT_ERR_WRITE_NOT_PERMITTED;
            *resp_len = 5;
            break;
        }

        /* Handle CTS write — set RTC time */
        if (handle == 0x15 && len >= 3 + 7) {
            uint32_t epoch = cts_to_epoch(&data[3]);
            rtc_set_time(epoch);
        }

        /* Handle CCC writes */
        if (handle == 0x12 && len >= 5) {
            bat_ccc = data[3] | (data[4] << 8);
        }

        resp[0] = ATT_WRITE_RSP;
        *resp_len = 1;
        break;
    }

    default:
        /* Unknown opcode → Error Response */
        resp[0] = ATT_ERROR_RSP;
        resp[1] = opcode;
        put16(&resp[2], 0x0000);
        resp[4] = 0x06; /* Request Not Supported */
        *resp_len = 5;
        break;
    }
}
