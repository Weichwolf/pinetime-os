#include <stdint.h>

/* RTC API for CTS */
extern void rtc_set_time(uint32_t epoch);
extern uint32_t rtc_get_time(void);
extern void rtc_decompose(uint32_t epoch, uint8_t *hour, uint8_t *min, uint8_t *sec,
                           uint16_t *year, uint8_t *month, uint8_t *day, uint8_t *weekday);

/* Battery */
extern uint8_t battery_percent(void);

/* Notifications */
extern void notify_push(const char *text);

/* Music */
extern void music_set_track(const char *name);
extern void music_set_artist(const char *name);
extern void music_set_playing(uint8_t state);

/* HR */
extern uint8_t hr_get_bpm(void);

#ifndef TEST_HOST
#include <stddef.h>
extern void *memcpy(void *dst, const void *src, size_t n);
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

#define PERM_READ   0x01
#define PERM_WRITE  0x02

/* UUIDs */
#define UUID_PRIMARY_SERVICE    0x2800
#define UUID_CHARACTERISTIC     0x2803
#define UUID_CCC_DESCRIPTOR     0x2902

/* InfiniTime custom UUID base (LE, bytes 0-11) */
static const uint8_t CUSTOM_BASE[12] = {
    0xd0, 0x42, 0x19, 0x3a, 0x3b, 0x43, 0x23, 0x8e, 0xfe, 0x48, 0xfc, 0x78
};

/* Build 128-bit UUID: base + cid(2) + sid(2) */
static void build_custom_uuid(uint8_t *dst, uint16_t cid, uint16_t sid) {
    for (int i = 0; i < 12; i++) dst[i] = CUSTOM_BASE[i];
    dst[12] = cid & 0xFF; dst[13] = cid >> 8;
    dst[14] = sid & 0xFF; dst[15] = sid >> 8;
}

/* --- Attribute Table --- */
typedef struct {
    uint16_t handle;
    uint16_t uuid16;    /* 0 if 128-bit UUID */
    uint8_t  perm;
    const void *value;
    uint8_t  val_len;
    uint16_t group_end; /* For primary service declarations */
} attr_t;

/* Static values */
static const char dev_name[] = "PineTime";
static const uint8_t appearance[] = { 0xC1, 0x00 };
static const char manufacturer[] = "PINE64";
static const char model[] = "PineTime";
static const char fw_rev[] = "0.1.0";

/* Dynamic values */
static uint8_t bat_level;
static uint8_t cts_value[10];
static uint16_t bat_ccc;
static uint8_t hr_bpm_val[2]; /* Flags + BPM */
static uint16_t hr_ccc;

/* Music state buffers (written by companion) */
static char music_track[48];
static char music_artist[48];
static uint8_t music_status;

/* ANS buffer */
static uint8_t ans_alert[64];

/* 128-bit UUID values for service declarations */
static uint8_t music_svc_uuid[16];
static uint8_t weather_svc_uuid[16];

/* 128-bit UUID values for characteristic declarations */
static uint8_t char_decl_track[19];   /* props(1) + handle(2) + uuid128(16) */
static uint8_t char_decl_artist[19];
static uint8_t char_decl_status[19];
static uint8_t char_decl_weather[19];

/* Characteristic declarations (16-bit UUID) */
/* Properties: Read=0x02, Write=0x08, Notify=0x10, WriteNoResp=0x04 */
static const uint8_t char_decl_name[]   = { 0x02, 0x03, 0x00, 0x00, 0x2A };
static const uint8_t char_decl_appear[] = { 0x02, 0x05, 0x00, 0x01, 0x2A };
static const uint8_t char_decl_manuf[]  = { 0x02, 0x09, 0x00, 0x29, 0x2A };
static const uint8_t char_decl_model[]  = { 0x02, 0x0B, 0x00, 0x24, 0x2A };
static const uint8_t char_decl_fwrev[]  = { 0x02, 0x0D, 0x00, 0x26, 0x2A };
static const uint8_t char_decl_bat[]    = { 0x12, 0x11, 0x00, 0x19, 0x2A };
static const uint8_t char_decl_cts[]    = { 0x0A, 0x15, 0x00, 0x2B, 0x2A };
static const uint8_t char_decl_alert[]  = { 0x08, 0x19, 0x00, 0x46, 0x2A };
static const uint8_t char_decl_hr[]     = { 0x10, 0x25, 0x00, 0x37, 0x2A };

static const attr_t attrs[] = {
    /* --- GAP Service (0x01-0x05) --- */
    { 0x01, UUID_PRIMARY_SERVICE, PERM_READ, (uint8_t[]){0x00, 0x18}, 2, 0x05 },
    { 0x02, UUID_CHARACTERISTIC,  PERM_READ, char_decl_name, 5, 0 },
    { 0x03, 0x2A00,               PERM_READ, dev_name, 8, 0 },
    { 0x04, UUID_CHARACTERISTIC,  PERM_READ, char_decl_appear, 5, 0 },
    { 0x05, 0x2A01,               PERM_READ, appearance, 2, 0 },

    /* --- DIS Service (0x08-0x0E) --- */
    { 0x08, UUID_PRIMARY_SERVICE, PERM_READ, (uint8_t[]){0x0A, 0x18}, 2, 0x0E },
    { 0x09, UUID_CHARACTERISTIC,  PERM_READ, char_decl_manuf, 5, 0 },
    { 0x0A, 0x2A29,               PERM_READ, manufacturer, 6, 0 },
    { 0x0B, UUID_CHARACTERISTIC,  PERM_READ, char_decl_model, 5, 0 },
    { 0x0C, 0x2A24,               PERM_READ, model, 8, 0 },
    { 0x0D, UUID_CHARACTERISTIC,  PERM_READ, char_decl_fwrev, 5, 0 },
    { 0x0E, 0x2A26,               PERM_READ, fw_rev, 5, 0 },

    /* --- Battery Service (0x0F-0x12) --- */
    { 0x0F, UUID_PRIMARY_SERVICE, PERM_READ, (uint8_t[]){0x0F, 0x18}, 2, 0x12 },
    { 0x10, UUID_CHARACTERISTIC,  PERM_READ, char_decl_bat, 5, 0 },
    { 0x11, 0x2A19,               PERM_READ, &bat_level, 1, 0 },
    { 0x12, UUID_CCC_DESCRIPTOR,  PERM_READ | PERM_WRITE, &bat_ccc, 2, 0 },

    /* --- CTS Service (0x13-0x16) --- */
    { 0x13, UUID_PRIMARY_SERVICE, PERM_READ, (uint8_t[]){0x05, 0x18}, 2, 0x16 },
    { 0x14, UUID_CHARACTERISTIC,  PERM_READ, char_decl_cts, 5, 0 },
    { 0x15, 0x2A2B,               PERM_READ | PERM_WRITE, cts_value, 10, 0 },
    { 0x16, UUID_CCC_DESCRIPTOR,  PERM_READ | PERM_WRITE, 0, 2, 0 },

    /* --- ANS Service (0x17-0x1A) --- */
    { 0x17, UUID_PRIMARY_SERVICE, PERM_READ, (uint8_t[]){0x11, 0x18}, 2, 0x1A },
    { 0x18, UUID_CHARACTERISTIC,  PERM_READ, char_decl_alert, 5, 0 },
    { 0x19, 0x2A46,               PERM_WRITE, ans_alert, 0, 0 },
    { 0x1A, UUID_CCC_DESCRIPTOR,  PERM_READ | PERM_WRITE, 0, 2, 0 },

    /* --- Music Service (0x1B-0x22) — Custom 128-bit UUID --- */
    { 0x1B, UUID_PRIMARY_SERVICE, PERM_READ, music_svc_uuid, 16, 0x22 },
    { 0x1C, UUID_CHARACTERISTIC,  PERM_READ, char_decl_track, 19, 0 },
    { 0x1D, 0,                    PERM_READ | PERM_WRITE, music_track, 0, 0 },
    { 0x1E, UUID_CHARACTERISTIC,  PERM_READ, char_decl_artist, 19, 0 },
    { 0x1F, 0,                    PERM_READ | PERM_WRITE, music_artist, 0, 0 },
    { 0x20, UUID_CHARACTERISTIC,  PERM_READ, char_decl_status, 19, 0 },
    { 0x21, 0,                    PERM_READ | PERM_WRITE, &music_status, 1, 0 },
    { 0x22, UUID_CCC_DESCRIPTOR,  PERM_READ | PERM_WRITE, 0, 2, 0 },

    /* --- HR Service (0x23-0x26) --- */
    { 0x23, UUID_PRIMARY_SERVICE, PERM_READ, (uint8_t[]){0x0D, 0x18}, 2, 0x26 },
    { 0x24, UUID_CHARACTERISTIC,  PERM_READ, char_decl_hr, 5, 0 },
    { 0x25, 0x2A37,               PERM_READ, hr_bpm_val, 2, 0 },
    { 0x26, UUID_CCC_DESCRIPTOR,  PERM_READ | PERM_WRITE, &hr_ccc, 2, 0 },
};

#define ATTR_COUNT (sizeof(attrs) / sizeof(attrs[0]))

static const attr_t *find_attr(uint16_t handle) {
    for (int i = 0; i < (int)ATTR_COUNT; i++)
        if (attrs[i].handle == handle) return &attrs[i];
    return 0;
}

static uint16_t att_mtu = 23;

static uint32_t cts_to_epoch(const uint8_t *cts) {
    uint16_t year = cts[0] | (cts[1] << 8);
    uint8_t month = cts[2], day = cts[3];
    uint8_t hour = cts[4], min = cts[5], sec = cts[6];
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

static void build_cts_value(void) {
    uint32_t epoch = rtc_get_time();
    uint8_t hour, min, sec, month, day, weekday;
    uint16_t year;
    rtc_decompose(epoch, &hour, &min, &sec, &year, &month, &day, &weekday);
    cts_value[0] = year & 0xFF; cts_value[1] = year >> 8;
    cts_value[2] = month; cts_value[3] = day;
    cts_value[4] = hour; cts_value[5] = min; cts_value[6] = sec;
    cts_value[7] = weekday; cts_value[8] = 0; cts_value[9] = 0;
}

static void put16(uint8_t *p, uint16_t v) { p[0] = v & 0xFF; p[1] = v >> 8; }

static void build_char_decl_128(uint8_t *buf, uint8_t props, uint16_t val_handle,
                                 uint16_t cid, uint16_t sid) {
    buf[0] = props;
    put16(&buf[1], val_handle);
    build_custom_uuid(buf + 3, cid, sid);
}

void ble_services_init(void) {
    att_mtu = 23;
    bat_ccc = 0;
    hr_ccc = 0;
    music_track[0] = 0;
    music_artist[0] = 0;
    music_status = 0;

    /* Build 128-bit UUID service declarations */
    build_custom_uuid(music_svc_uuid, 0, 0);
    build_custom_uuid(weather_svc_uuid, 0, 4);

    /* Build 128-bit UUID characteristic declarations */
    build_char_decl_128(char_decl_track,  0x08, 0x1D, 1, 0); /* Write */
    build_char_decl_128(char_decl_artist, 0x08, 0x1F, 2, 0);
    build_char_decl_128(char_decl_status, 0x08, 0x21, 4, 0);
    /* Weather not in table yet, but prep for future */
    build_char_decl_128(char_decl_weather, 0x08, 0, 1, 4);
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
        att_mtu = client_mtu < 33 ? client_mtu : 33; /* 33 = MAXLEN(37) - L2CAP(4) */
        resp[0] = ATT_MTU_RSP;
        put16(&resp[1], att_mtu);
        *resp_len = 3;
        break;
    }

    case ATT_READ_BY_GROUP_REQ: {
        if (len < 7) break;
        uint16_t start = data[1] | (data[2] << 8);
        uint16_t end = data[3] | (data[4] << 8);
        uint16_t uuid = data[5] | (data[6] << 8);

        if (uuid != UUID_PRIMARY_SERVICE) {
            resp[0] = ATT_ERROR_RSP; resp[1] = opcode;
            put16(&resp[2], start); resp[4] = ATT_ERR_ATTR_NOT_FOUND;
            *resp_len = 5; break;
        }

        /* Determine entry length from first matching service */
        resp[0] = ATT_READ_BY_GROUP_RSP;
        uint16_t pos = 2;
        int found = 0;
        uint8_t entry_len = 0;

        for (int i = 0; i < (int)ATTR_COUNT; i++) {
            if (attrs[i].handle < start || attrs[i].handle > end) continue;
            if (attrs[i].uuid16 != UUID_PRIMARY_SERVICE) continue;

            uint8_t this_len = 4 + attrs[i].val_len; /* handle(2) + end_group(2) + value */
            if (!found) { entry_len = this_len; resp[1] = entry_len; }
            else if (this_len != entry_len) break; /* Different size → stop */
            if (pos + entry_len > att_mtu) break;

            put16(&resp[pos], attrs[i].handle);
            put16(&resp[pos + 2], attrs[i].group_end);
            memcpy(&resp[pos + 4], attrs[i].value, attrs[i].val_len);
            pos += entry_len;
            found++;
        }

        if (found) { *resp_len = pos; }
        else {
            resp[0] = ATT_ERROR_RSP; resp[1] = opcode;
            put16(&resp[2], start); resp[4] = ATT_ERR_ATTR_NOT_FOUND;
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
            if (!found) { entry_len = this_len; resp[1] = entry_len; }
            else if (this_len != entry_len) break;
            if (pos + entry_len > att_mtu) break;

            put16(&resp[pos], attrs[i].handle);
            memcpy(&resp[pos + 2], attrs[i].value, attrs[i].val_len);
            pos += entry_len;
            found++;
        }

        if (found) { *resp_len = pos; }
        else {
            resp[0] = ATT_ERROR_RSP; resp[1] = opcode;
            put16(&resp[2], start); resp[4] = ATT_ERR_ATTR_NOT_FOUND;
            *resp_len = 5;
        }
        break;
    }

    case ATT_FIND_INFO_REQ: {
        if (len < 5) break;
        uint16_t start = data[1] | (data[2] << 8);
        uint16_t end = data[3] | (data[4] << 8);

        resp[0] = ATT_FIND_INFO_RSP;
        resp[1] = 0x01; /* 16-bit UUIDs */
        uint16_t pos = 2;
        int found = 0;

        for (int i = 0; i < (int)ATTR_COUNT; i++) {
            if (attrs[i].handle < start || attrs[i].handle > end) continue;
            if (attrs[i].uuid16 == 0) continue; /* Skip 128-bit UUID attrs in 16-bit format */
            if (pos + 4 > att_mtu) break;
            put16(&resp[pos], attrs[i].handle);
            put16(&resp[pos + 2], attrs[i].uuid16);
            pos += 4;
            found++;
        }

        if (found) { *resp_len = pos; }
        else {
            resp[0] = ATT_ERROR_RSP; resp[1] = opcode;
            put16(&resp[2], start); resp[4] = ATT_ERR_ATTR_NOT_FOUND;
            *resp_len = 5;
        }
        break;
    }

    case ATT_READ_REQ: {
        if (len < 3) break;
        uint16_t handle = data[1] | (data[2] << 8);
        const attr_t *a = find_attr(handle);

        if (!a) {
            resp[0] = ATT_ERROR_RSP; resp[1] = opcode;
            put16(&resp[2], handle); resp[4] = ATT_ERR_ATTR_NOT_FOUND;
            *resp_len = 5; break;
        }
        if (!(a->perm & PERM_READ)) {
            resp[0] = ATT_ERROR_RSP; resp[1] = opcode;
            put16(&resp[2], handle); resp[4] = ATT_ERR_READ_NOT_PERMITTED;
            *resp_len = 5; break;
        }

        /* Dynamic values */
        if (handle == 0x11) bat_level = battery_percent();
        if (handle == 0x15) build_cts_value();
        if (handle == 0x25) { hr_bpm_val[0] = 0; hr_bpm_val[1] = hr_get_bpm(); }

        resp[0] = ATT_READ_RSP;
        uint8_t copy_len = a->val_len;
        if (1 + copy_len > att_mtu) copy_len = att_mtu - 1;
        if (a->value && copy_len)
            memcpy(&resp[1], a->value, copy_len);
        *resp_len = 1 + copy_len;
        break;
    }

    case ATT_WRITE_REQ: {
        if (len < 3) break;
        uint16_t handle = data[1] | (data[2] << 8);
        const attr_t *a = find_attr(handle);

        if (!a) {
            resp[0] = ATT_ERROR_RSP; resp[1] = opcode;
            put16(&resp[2], handle); resp[4] = ATT_ERR_ATTR_NOT_FOUND;
            *resp_len = 5; break;
        }
        if (!(a->perm & PERM_WRITE)) {
            resp[0] = ATT_ERROR_RSP; resp[1] = opcode;
            put16(&resp[2], handle); resp[4] = ATT_ERR_WRITE_NOT_PERMITTED;
            *resp_len = 5; break;
        }

        uint16_t data_len = len - 3;
        const uint8_t *val = &data[3];

        /* CTS: set RTC time */
        if (handle == 0x15 && data_len >= 7) {
            rtc_set_time(cts_to_epoch(val));
        }
        /* CCC writes */
        else if (handle == 0x12 && data_len >= 2) { bat_ccc = val[0] | (val[1] << 8); }
        else if (handle == 0x26 && data_len >= 2) { hr_ccc = val[0] | (val[1] << 8); }
        /* ANS: New Alert */
        else if (handle == 0x19 && data_len >= 3) {
            /* CategoryID(1) + NumAlerts(1) + Text */
            char text[62];
            uint16_t tlen = data_len - 2;
            if (tlen > 61) tlen = 61;
            for (int i = 0; i < tlen; i++) text[i] = val[2 + i];
            text[tlen] = 0;
            notify_push(text);
        }
        /* Music: Track */
        else if (handle == 0x1D && data_len > 0) {
            char buf[48];
            uint16_t n = data_len > 47 ? 47 : data_len;
            for (int i = 0; i < n; i++) buf[i] = val[i];
            buf[n] = 0;
            music_set_track(buf);
        }
        /* Music: Artist */
        else if (handle == 0x1F && data_len > 0) {
            char buf[48];
            uint16_t n = data_len > 47 ? 47 : data_len;
            for (int i = 0; i < n; i++) buf[i] = val[i];
            buf[n] = 0;
            music_set_artist(buf);
        }
        /* Music: Status */
        else if (handle == 0x21 && data_len >= 1) {
            music_set_playing(val[0]);
        }

        resp[0] = ATT_WRITE_RSP;
        *resp_len = 1;
        break;
    }

    default:
        resp[0] = ATT_ERROR_RSP; resp[1] = opcode;
        put16(&resp[2], 0x0000); resp[4] = 0x06;
        *resp_len = 5;
        break;
    }
}
