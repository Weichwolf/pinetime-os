#include <stdint.h>

extern void gradient_fill_v(uint16_t *buf, uint16_t w, uint16_t h,
                            uint16_t c_top, uint16_t c_bot,
                            uint16_t y_off, uint16_t y_total);
extern int font_draw_small(uint16_t *buf, uint16_t buf_w,
                           int x, int y, int tile_y, int tile_h,
                           const char *str, uint16_t color);
extern int font_measure_small(const char *str);
extern void *memcpy(void *dst, const void *src, uint32_t n);

#define W 240
#define H 240
#define WHITE  0xFFFF
#define GRAY   0xBDF7
#define YELLOW 0xFFE0

#define NOTIFY_MAX      8
#define NOTIFY_TEXT_LEN  64

typedef struct {
    char text[NOTIFY_TEXT_LEN];
    uint8_t used;
} notification_t;

static notification_t notifications[NOTIFY_MAX];
static uint8_t notify_count;
static uint8_t notify_scroll; /* Top visible index */

void notify_init(void) {
    notify_count = 0;
    notify_scroll = 0;
    for (int i = 0; i < NOTIFY_MAX; i++)
        notifications[i].used = 0;
}

void notify_push(const char *text) {
    /* Shift all down, insert at top */
    if (notify_count < NOTIFY_MAX) notify_count++;
    for (int i = NOTIFY_MAX - 1; i > 0; i--)
        notifications[i] = notifications[i - 1];

    /* Copy text */
    int j = 0;
    while (text[j] && j < NOTIFY_TEXT_LEN - 1) {
        notifications[0].text[j] = text[j];
        j++;
    }
    notifications[0].text[j] = 0;
    notifications[0].used = 1;
}

uint8_t notify_get_count(void) {
    return notify_count;
}

void notify_draw(uint16_t *buf, uint16_t y, uint16_t h) {
    gradient_fill_v(buf, W, h, 0x0010, 0x0008, y, H);

    const char *title = "Notifications";
    int tw = font_measure_small(title);
    font_draw_small(buf, W, (W - tw) / 2, 10, y, h, title, WHITE);

    if (notify_count == 0) {
        const char *empty = "No notifications";
        int ew = font_measure_small(empty);
        font_draw_small(buf, W, (W - ew) / 2, 110, y, h, empty, GRAY);
        return;
    }

    /* Draw visible notifications */
    for (int i = 0; i < 6 && (notify_scroll + i) < notify_count; i++) {
        int idx = notify_scroll + i;
        int ny = 40 + i * 30;
        font_draw_small(buf, W, 10, ny, y, h,
                       notifications[idx].text, YELLOW);
    }
}
