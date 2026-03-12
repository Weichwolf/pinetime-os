#include <stdint.h>

extern void render_fill(uint16_t *buf, uint16_t color, uint32_t pixels);
extern int font_draw_small(uint16_t *buf, uint16_t buf_w,
                           int x, int y, int tile_y, int tile_h,
                           const char *str, uint16_t color);
extern uint16_t touch_x(void);
extern uint16_t touch_y(void);
extern uint8_t touch_active(void);
extern void ui_mark_dirty(void);

#define W 240
#define H 240
#define CANVAS_BITS ((W * H + 7) / 8)

/* 1-bit canvas: 240×240 = 7200 bytes */
static uint8_t canvas[CANVAS_BITS];
static uint16_t draw_color;
static uint8_t color_idx;

static const uint16_t palette[] = {
    0xFFFF, /* white */
    0xF800, /* red */
    0x07E0, /* green */
    0x001F, /* blue */
    0xFFE0, /* yellow */
    0x07FF, /* cyan */
    0xF81F, /* magenta */
};
#define PALETTE_COUNT 7

static void canvas_set(int x, int y) {
    if (x < 0 || x >= W || y < 0 || y >= H) return;
    int idx = y * W + x;
    canvas[idx / 8] |= (1 << (idx % 8));
}

static int canvas_get(int x, int y) {
    int idx = y * W + x;
    return (canvas[idx / 8] >> (idx % 8)) & 1;
}

/* Draw a thick dot (radius 3) */
static void paint_dot(int cx, int cy) {
    for (int dy = -3; dy <= 3; dy++)
        for (int dx = -3; dx <= 3; dx++)
            if (dx * dx + dy * dy <= 9)
                canvas_set(cx + dx, cy + dy);
}

void paint_init(void) {
    for (int i = 0; i < CANVAS_BITS; i++) canvas[i] = 0;
    color_idx = 0;
    draw_color = palette[0];
}

void paint_handle_gesture(uint8_t gesture) {
    if (gesture == 5) { /* TAP — draw at touch position */
        paint_dot(touch_x(), touch_y());
        ui_mark_dirty();
    } else if (gesture == 3) { /* SWIPE_LEFT — prev color */
        if (color_idx > 0) color_idx--;
        else color_idx = PALETTE_COUNT - 1;
        draw_color = palette[color_idx];
        ui_mark_dirty();
    } else if (gesture == 4) { /* SWIPE_RIGHT — next color */
        color_idx = (color_idx + 1) % PALETTE_COUNT;
        draw_color = palette[color_idx];
        ui_mark_dirty();
    } else if (gesture == 2) { /* SWIPE_UP — clear canvas */
        for (int i = 0; i < CANVAS_BITS; i++) canvas[i] = 0;
        ui_mark_dirty();
    }
}

void paint_draw(uint16_t *buf, uint16_t y, uint16_t h) {
    /* Black background */
    render_fill(buf, 0x0000, W * h);

    /* Draw canvas pixels in current color */
    for (int ty = 0; ty < (int)h; ty++) {
        int screen_y = (int)y + ty;
        for (int x = 0; x < W; x++) {
            if (canvas_get(x, screen_y))
                buf[ty * W + x] = draw_color;
        }
    }

    /* Color indicator: small square top-right */
    if (y == 0) {
        for (int dy = 2; dy < 10; dy++)
            for (int dx = W - 12; dx < W - 2; dx++)
                buf[dy * W + dx] = draw_color;
    }
}
