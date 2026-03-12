#include <stdint.h>

extern uint32_t rtc_get_time(void);
extern void rtc_decompose(uint32_t epoch, uint8_t *hour, uint8_t *min, uint8_t *sec,
                           uint16_t *year, uint8_t *month, uint8_t *day, uint8_t *weekday);
extern uint8_t battery_percent(void);

extern void gradient_fill_v(uint16_t *buf, uint16_t w, uint16_t h,
                            uint16_t c_top, uint16_t c_bot,
                            uint16_t y_off, uint16_t y_total);
extern int font_draw_big(uint16_t *buf, uint16_t buf_w,
                         int x, int y, int tile_y, int tile_h,
                         const char *str, uint16_t color);
extern int font_draw_small(uint16_t *buf, uint16_t buf_w,
                           int x, int y, int tile_y, int tile_h,
                           const char *str, uint16_t color);
extern int font_measure_big(const char *str);
extern int font_measure_small(const char *str);

/* Icons */
extern void icon_battery(uint16_t *buf, uint16_t buf_w,
                         int x, int y, int tile_y, int tile_h,
                         uint8_t percent, uint16_t color);
extern void icon_bluetooth(uint16_t *buf, uint16_t buf_w,
                           int x, int y, int tile_y, int tile_h,
                           uint16_t color);

/* BLE */
extern uint8_t ble_is_connected(void);

/* Steps + HR */
extern void accel_read_steps(void);
extern uint32_t accel_get_steps(void);
extern uint8_t hr_get_bpm(void);
extern void icon_heart(uint16_t *buf, uint16_t buf_w,
                       int x, int y, int tile_y, int tile_h, uint16_t color);
extern void icon_steps(uint16_t *buf, uint16_t buf_w,
                       int x, int y, int tile_y, int tile_h, uint16_t color);

/* Performance */
extern uint32_t render_get_frame_us(void);

/* Analog watchface */
extern void watchface_analog_init(void);
extern void watchface_analog_update(void);
extern void watchface_analog_draw(uint16_t *buf, uint16_t y, uint16_t h);

/* Watchface selection */
#define WATCHFACE_DIGITAL 0
#define WATCHFACE_ANALOG  1
#define WATCHFACE_COUNT   2

static uint8_t current_face;

uint8_t watchface_get_face(void) { return current_face; }

void watchface_set_face(uint8_t id) {
    if (id >= WATCHFACE_COUNT) return;
    current_face = id;
}

void watchface_next_face(void) {
    current_face = (current_face + 1) % WATCHFACE_COUNT;
}

/* Gradient colors */
#define COLOR_TOP   0x000F  /* dark blue */
#define COLOR_BOT   0x4008  /* dark purple */
#define COLOR_TIME  0xFFFF  /* white */
#define COLOR_DATE  0xBDF7  /* light gray */
#define COLOR_BAT   0x07E0  /* green */

#define DISPLAY_W   240
#define DISPLAY_H   240

static const char *weekday_names[] = {
    "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"
};

static const char *month_names[] = {
    "Jan", "Feb", "Mar", "Apr", "May", "Jun",
    "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
};

static char time_str[6];   /* "HH:MM" */
static char date_str[20];  /* "Thu, 12 Mar 2026" */
static char bat_str[5];    /* "85%" */
static char steps_str[8];  /* "12345" */
static char hr_str[4];     /* "72" */

static void uint_to_str_short(uint32_t v, char *buf) {
    char tmp[8];
    int i = 0;
    if (v == 0) { buf[0] = '0'; buf[1] = 0; return; }
    while (v > 0) { tmp[i++] = '0' + v % 10; v /= 10; }
    for (int j = 0; j < i; j++) buf[j] = tmp[i - 1 - j];
    buf[i] = 0;
}

static void format_time(void) {
    uint8_t h, m, s, wd, mo, d;
    uint16_t y;
    uint32_t epoch = rtc_get_time();
    rtc_decompose(epoch, &h, &m, &s, &y, &mo, &d, &wd);

    time_str[0] = '0' + h / 10;
    time_str[1] = '0' + h % 10;
    time_str[2] = ':';
    time_str[3] = '0' + m / 10;
    time_str[4] = '0' + m % 10;
    time_str[5] = 0;

    /* "Thu, 12 Mar 2026" */
    const char *wn = weekday_names[wd];
    const char *mn = month_names[mo - 1];

    char *p = date_str;
    *p++ = wn[0]; *p++ = wn[1]; *p++ = wn[2];
    *p++ = ','; *p++ = ' ';
    if (d >= 10) *p++ = '0' + d / 10;
    *p++ = '0' + d % 10;
    *p++ = ' ';
    *p++ = mn[0]; *p++ = mn[1]; *p++ = mn[2];
    *p++ = ' ';
    *p++ = '0' + (y / 1000) % 10;
    *p++ = '0' + (y / 100) % 10;
    *p++ = '0' + (y / 10) % 10;
    *p++ = '0' + y % 10;
    *p = 0;

    /* Steps */
    accel_read_steps();
    uint_to_str_short(accel_get_steps(), steps_str);

    /* Heart rate */
    uint8_t bpm = hr_get_bpm();
    if (bpm > 0) uint_to_str_short(bpm, hr_str);
    else { hr_str[0] = '-'; hr_str[1] = '-'; hr_str[2] = 0; }

    uint8_t pct = battery_percent();
    if (pct >= 100) {
        bat_str[0] = '1'; bat_str[1] = '0'; bat_str[2] = '0';
        bat_str[3] = '%'; bat_str[4] = 0;
    } else {
        bat_str[0] = (pct >= 10) ? '0' + pct / 10 : ' ';
        bat_str[1] = '0' + pct % 10;
        bat_str[2] = '%'; bat_str[3] = 0;
    }
}

/* Digital watchface tile */
static void watchface_digital_draw(uint16_t *buf, uint16_t y, uint16_t h) {
    gradient_fill_v(buf, DISPLAY_W, h, COLOR_TOP, COLOR_BOT, y, DISPLAY_H);

    int time_w = font_measure_big(time_str);
    int time_x = (DISPLAY_W - time_w) / 2;
    font_draw_big(buf, DISPLAY_W, time_x, 80, y, h, time_str, COLOR_TIME);

    int date_w = font_measure_small(date_str);
    int date_x = (DISPLAY_W - date_w) / 2;
    font_draw_small(buf, DISPLAY_W, date_x, 140, y, h, date_str, COLOR_DATE);

    /* Battery icon + text */
    icon_battery(buf, DISPLAY_W, 175, 5, y, h, battery_percent(), COLOR_BAT);
    font_draw_small(buf, DISPLAY_W, 195, 5, y, h, bat_str, COLOR_BAT);

    /* BLE icon top-left (only when connected) */
    if (ble_is_connected())
        icon_bluetooth(buf, DISPLAY_W, 5, 5, y, h, 0x07FF); /* cyan */

    /* Steps bottom-left */
    icon_steps(buf, DISPLAY_W, 10, 200, y, h, 0x07E0);  /* green */
    font_draw_small(buf, DISPLAY_W, 26, 200, y, h, steps_str, 0xFFFF);

    /* HR bottom-right */
    uint16_t hr_color = (hr_str[0] == '-') ? 0x4208 : 0xF800; /* dim gray or red */
    int hr_w = font_measure_small(hr_str);
    icon_heart(buf, DISPLAY_W, 230 - 16 - hr_w - 2, 200, y, h, hr_color);
    font_draw_small(buf, DISPLAY_W, 230 - hr_w, 200, y, h, hr_str, 0xFFFF);

    /* Frame time (bottom-left, dim) */
    uint32_t us = render_get_frame_us();
    if (us > 0) {
        char fps_str[12];
        char *p = fps_str;
        uint32_t ms = us / 1000;
        if (ms >= 100) *p++ = '0' + (ms / 100) % 10;
        if (ms >= 10) *p++ = '0' + (ms / 10) % 10;
        *p++ = '0' + ms % 10;
        *p++ = 'm'; *p++ = 's';
        *p = 0;
        font_draw_small(buf, DISPLAY_W, 5, 225, y, h, fps_str, 0x4208);
    }
}

/* Dispatch to active watchface */
void watchface_draw_tile(uint16_t *buf, uint16_t y, uint16_t h) {
    if (current_face == WATCHFACE_ANALOG)
        watchface_analog_draw(buf, y, h);
    else
        watchface_digital_draw(buf, y, h);
}

void watchface_update(void) {
    format_time();
    if (current_face == WATCHFACE_ANALOG)
        watchface_analog_update();
}

void watchface_init(void) {
    format_time();
    watchface_analog_init();
}
