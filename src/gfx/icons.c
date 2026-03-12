#include <stdint.h>

/* Draw a filled rectangle clipped to tile buffer */
static void icon_rect(uint16_t *buf, uint16_t buf_w,
                      int x, int y, int w, int h,
                      int tile_y, int tile_h, uint16_t color) {
    for (int dy = 0; dy < h; dy++) {
        int sy = y + dy - tile_y;
        if (sy < 0 || sy >= tile_h) continue;
        for (int dx = 0; dx < w; dx++) {
            int px = x + dx;
            if (px >= 0 && px < (int)buf_w)
                buf[sy * buf_w + px] = color;
        }
    }
}

/* Battery icon: 16×10, shows 0-4 bars based on percent */
void icon_battery(uint16_t *buf, uint16_t buf_w,
                  int x, int y, int tile_y, int tile_h,
                  uint8_t percent, uint16_t color) {
    /* Outline: 14×10 body + 2×4 terminal */
    icon_rect(buf, buf_w, x, y,     14, 1,  tile_y, tile_h, color); /* top */
    icon_rect(buf, buf_w, x, y + 9, 14, 1,  tile_y, tile_h, color); /* bottom */
    icon_rect(buf, buf_w, x, y,      1, 10, tile_y, tile_h, color); /* left */
    icon_rect(buf, buf_w, x + 13, y, 1, 10, tile_y, tile_h, color); /* right */
    icon_rect(buf, buf_w, x + 14, y + 3, 2, 4, tile_y, tile_h, color); /* terminal */

    /* Fill bars: up to 4, each 2×6 with 1px gap */
    int bars = percent >= 87 ? 4 : percent >= 62 ? 3 : percent >= 37 ? 2 : percent >= 12 ? 1 : 0;
    uint16_t fill = percent <= 20 ? 0xF800 : color; /* red when low */
    for (int i = 0; i < bars; i++)
        icon_rect(buf, buf_w, x + 2 + i * 3, y + 2, 2, 6, tile_y, tile_h, fill);
}

/* Bluetooth icon: 8×12 rune shape */
void icon_bluetooth(uint16_t *buf, uint16_t buf_w,
                    int x, int y, int tile_y, int tile_h,
                    uint16_t color) {
    /* Central vertical bar */
    icon_rect(buf, buf_w, x + 3, y, 2, 12, tile_y, tile_h, color);
    /* Top-right arrow */
    icon_rect(buf, buf_w, x + 5, y + 1, 1, 1, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 6, y + 2, 1, 1, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 7, y + 3, 1, 1, tile_y, tile_h, color);
    /* Cross-right upper */
    icon_rect(buf, buf_w, x + 6, y + 4, 1, 1, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 5, y + 5, 1, 1, tile_y, tile_h, color);
    /* Left upper arm */
    icon_rect(buf, buf_w, x + 2, y + 4, 1, 1, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 1, y + 3, 1, 1, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x,     y + 2, 1, 1, tile_y, tile_h, color);
    /* Cross-right lower */
    icon_rect(buf, buf_w, x + 5, y + 6, 1, 1, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 6, y + 7, 1, 1, tile_y, tile_h, color);
    /* Bottom-right arrow */
    icon_rect(buf, buf_w, x + 7, y + 8, 1, 1, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 6, y + 9, 1, 1, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 5, y + 10, 1, 1, tile_y, tile_h, color);
    /* Left lower arm */
    icon_rect(buf, buf_w, x + 2, y + 7, 1, 1, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 1, y + 8, 1, 1, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x,     y + 9, 1, 1, tile_y, tile_h, color);
}

/* Heart icon: 11×10 */
void icon_heart(uint16_t *buf, uint16_t buf_w,
                int x, int y, int tile_y, int tile_h,
                uint16_t color) {
    /* Row 0: two bumps */
    icon_rect(buf, buf_w, x + 1, y,     3, 1, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 7, y,     3, 1, tile_y, tile_h, color);
    /* Row 1: wider bumps */
    icon_rect(buf, buf_w, x,     y + 1, 5, 1, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 6, y + 1, 5, 1, tile_y, tile_h, color);
    /* Rows 2-3: full width */
    icon_rect(buf, buf_w, x, y + 2, 11, 2, tile_y, tile_h, color);
    /* Row 4-5: taper */
    icon_rect(buf, buf_w, x + 1, y + 4, 9, 1, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 2, y + 5, 7, 1, tile_y, tile_h, color);
    /* Row 6-7 */
    icon_rect(buf, buf_w, x + 3, y + 6, 5, 1, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 4, y + 7, 3, 1, tile_y, tile_h, color);
    /* Row 8: point */
    icon_rect(buf, buf_w, x + 5, y + 8, 1, 1, tile_y, tile_h, color);
}

/* --- Launcher Icons (20×20) --- */

/* Bell/Notification icon: 20×20 */
void icon_bell(uint16_t *buf, uint16_t buf_w,
               int x, int y, int tile_y, int tile_h, uint16_t color) {
    /* Clapper top dot */
    icon_rect(buf, buf_w, x + 9, y, 2, 2, tile_y, tile_h, color);
    /* Bell dome */
    icon_rect(buf, buf_w, x + 7, y + 2, 6, 1, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 5, y + 3, 10, 1, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 4, y + 4, 12, 1, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 3, y + 5, 14, 6, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 2, y + 11, 16, 2, tile_y, tile_h, color);
    /* Brim */
    icon_rect(buf, buf_w, x, y + 13, 20, 2, tile_y, tile_h, color);
    /* Clapper bottom */
    icon_rect(buf, buf_w, x + 7, y + 15, 6, 2, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 8, y + 17, 4, 1, tile_y, tile_h, color);
}

/* Music note icon: 20×20 */
void icon_music(uint16_t *buf, uint16_t buf_w,
                int x, int y, int tile_y, int tile_h, uint16_t color) {
    /* Vertical stems */
    icon_rect(buf, buf_w, x + 5, y + 2, 2, 14, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 14, y, 2, 14, tile_y, tile_h, color);
    /* Connecting bar */
    icon_rect(buf, buf_w, x + 5, y, 11, 2, tile_y, tile_h, color);
    /* Left note head */
    icon_rect(buf, buf_w, x + 1, y + 14, 6, 2, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x, y + 15, 7, 2, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 1, y + 17, 6, 2, tile_y, tile_h, color);
    /* Right note head */
    icon_rect(buf, buf_w, x + 10, y + 12, 6, 2, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 9, y + 13, 7, 2, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 10, y + 15, 6, 2, tile_y, tile_h, color);
}

/* Paddle/game icon: 20×20 */
void icon_paddle(uint16_t *buf, uint16_t buf_w,
                 int x, int y, int tile_y, int tile_h, uint16_t color) {
    /* Paddle (left bar) */
    icon_rect(buf, buf_w, x + 1, y + 5, 3, 10, tile_y, tile_h, color);
    /* Ball */
    icon_rect(buf, buf_w, x + 9, y + 8, 4, 4, tile_y, tile_h, color);
    /* Net (dashed center line) */
    icon_rect(buf, buf_w, x + 17, y, 2, 3, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 17, y + 5, 2, 3, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 17, y + 10, 2, 3, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 17, y + 15, 2, 3, tile_y, tile_h, color);
}

/* Paint/brush icon: 20×20 */
void icon_paint(uint16_t *buf, uint16_t buf_w,
                int x, int y, int tile_y, int tile_h, uint16_t color) {
    /* Brush tip */
    icon_rect(buf, buf_w, x + 2, y + 14, 4, 2, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 1, y + 16, 5, 2, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x, y + 18, 4, 2, tile_y, tile_h, color);
    /* Handle */
    icon_rect(buf, buf_w, x + 5, y + 10, 4, 5, tile_y, tile_h, color);
    /* Ferrule */
    icon_rect(buf, buf_w, x + 6, y + 8, 5, 3, tile_y, tile_h, color);
    /* Bristle area */
    icon_rect(buf, buf_w, x + 8, y + 2, 6, 7, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 10, y, 6, 3, tile_y, tile_h, color);
}

/* Flashlight/bolt icon: 20×20 */
void icon_flash(uint16_t *buf, uint16_t buf_w,
                int x, int y, int tile_y, int tile_h, uint16_t color) {
    /* Lightning bolt shape */
    icon_rect(buf, buf_w, x + 8, y, 4, 2, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 7, y + 2, 4, 2, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 6, y + 4, 4, 2, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 5, y + 6, 4, 2, tile_y, tile_h, color);
    /* Horizontal bar */
    icon_rect(buf, buf_w, x + 4, y + 8, 10, 3, tile_y, tile_h, color);
    /* Lower bolt */
    icon_rect(buf, buf_w, x + 9, y + 11, 4, 2, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 8, y + 13, 4, 2, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 7, y + 15, 4, 2, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 6, y + 17, 4, 3, tile_y, tile_h, color);
}

/* Gear/settings icon: 20×20 */
void icon_gear(uint16_t *buf, uint16_t buf_w,
               int x, int y, int tile_y, int tile_h, uint16_t color) {
    /* Center ring (filled circle-ish with hole) */
    icon_rect(buf, buf_w, x + 6, y + 6, 8, 8, tile_y, tile_h, color);
    /* Hole in center */
    icon_rect(buf, buf_w, x + 8, y + 8, 4, 4, tile_y, tile_h, 0x0000);
    /* Teeth: top, bottom, left, right, and diagonals */
    icon_rect(buf, buf_w, x + 8, y, 4, 4, tile_y, tile_h, color);       /* top */
    icon_rect(buf, buf_w, x + 8, y + 16, 4, 4, tile_y, tile_h, color);  /* bottom */
    icon_rect(buf, buf_w, x, y + 8, 4, 4, tile_y, tile_h, color);       /* left */
    icon_rect(buf, buf_w, x + 16, y + 8, 4, 4, tile_y, tile_h, color);  /* right */
    /* Diagonal teeth */
    icon_rect(buf, buf_w, x + 2, y + 2, 4, 4, tile_y, tile_h, color);   /* top-left */
    icon_rect(buf, buf_w, x + 14, y + 2, 4, 4, tile_y, tile_h, color);  /* top-right */
    icon_rect(buf, buf_w, x + 2, y + 14, 4, 4, tile_y, tile_h, color);  /* bottom-left */
    icon_rect(buf, buf_w, x + 14, y + 14, 4, 4, tile_y, tile_h, color); /* bottom-right */
}

/* --- Status Icons (small) --- */

/* Steps icon: simple shoe/footprint 8×12 */
void icon_steps(uint16_t *buf, uint16_t buf_w,
                int x, int y, int tile_y, int tile_h,
                uint16_t color) {
    /* Sole */
    icon_rect(buf, buf_w, x + 1, y + 8,  6, 1, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x,     y + 9,  7, 1, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x,     y + 10, 7, 1, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 1, y + 11, 6, 1, tile_y, tile_h, color);
    /* Heel */
    icon_rect(buf, buf_w, x + 2, y + 5, 4, 1, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 1, y + 6, 5, 2, tile_y, tile_h, color);
    /* Toes */
    icon_rect(buf, buf_w, x + 1, y,     2, 2, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 4, y + 1, 2, 2, tile_y, tile_h, color);
    icon_rect(buf, buf_w, x + 6, y + 3, 2, 2, tile_y, tile_h, color);
}
