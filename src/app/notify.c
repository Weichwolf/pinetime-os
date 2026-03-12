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
static uint8_t notify_new_flag;  /* Set by notify_push, cleared by consumer */
static int16_t scroll_y;       /* Current scroll offset in pixels */
static int16_t scroll_target;  /* Target scroll offset */
#define ITEM_H      30
#define SCROLL_STEP 10  /* pixels per animation frame */
#define CONTENT_Y   40  /* first item y position */

void notify_init(void) {
    scroll_y = 0;
    scroll_target = 0;
}

void notify_clear(void) {
    notify_count = 0;
    notify_new_flag = 0;
    scroll_y = 0;
    scroll_target = 0;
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
    notify_new_flag = 1;
}

uint8_t notify_get_count(void) {
    return notify_count;
}

uint8_t notify_has_new(void) {
    uint8_t f = notify_new_flag;
    notify_new_flag = 0;
    return f;
}

/* Scroll one item up (swipe up = content moves up = see items further down) */
void notify_scroll_down(void) {
    int16_t max_scroll = (notify_count > 6) ? (notify_count - 6) * ITEM_H : 0;
    scroll_target += ITEM_H;
    if (scroll_target > max_scroll) scroll_target = max_scroll;
}

void notify_scroll_up(void) {
    scroll_target -= ITEM_H;
    if (scroll_target < 0) scroll_target = 0;
}

/* Returns 1 if animation still in progress */
uint8_t notify_animate(void) {
    if (scroll_y == scroll_target) return 0;
    if (scroll_y < scroll_target) {
        scroll_y += SCROLL_STEP;
        if (scroll_y > scroll_target) scroll_y = scroll_target;
    } else {
        scroll_y -= SCROLL_STEP;
        if (scroll_y < scroll_target) scroll_y = scroll_target;
    }
    return 1;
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

    /* Draw all notifications with scroll offset */
    for (int i = 0; i < notify_count; i++) {
        int ny = CONTENT_Y + i * ITEM_H - scroll_y;
        if (ny > H) break;          /* below screen */
        if (ny + ITEM_H < 0) continue; /* above screen */
        font_draw_small(buf, W, 10, ny, y, h,
                       notifications[i].text, YELLOW);
    }
}
