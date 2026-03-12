#include <stdint.h>

extern uint32_t rtc_get_time(void);
extern void rtc_decompose(uint32_t epoch, uint8_t *hour, uint8_t *min, uint8_t *sec,
                           uint16_t *year, uint8_t *month, uint8_t *day, uint8_t *weekday);
extern uint8_t battery_percent(void);

extern void gradient_fill_v(uint16_t *buf, uint16_t w, uint16_t h,
                            uint16_t c_top, uint16_t c_bot,
                            uint16_t y_off, uint16_t y_total);
extern int font_draw_small(uint16_t *buf, uint16_t buf_w,
                           int x, int y, int tile_y, int tile_h,
                           const char *str, uint16_t color);
extern int font_measure_small(const char *str);

#define W 240
#define H 240
#define CX 120
#define CY 120
#define WHITE  0xFFFF
#define GRAY   0xBDF7
#define RED    0xF800
#define GREEN  0x07E0
#define CYAN   0x07FF

/* Gradient colors */
#define BG_TOP  0x0008
#define BG_BOT  0x2010

/* Sin/cos table: 60 entries (0..59 = 0..354 degrees, 6 degrees each) */
/* Values × 1024 (fixed-point 10.10) */
static const int16_t sin_table[60] = {
       0,  107,  213,  316,  416,  512,  601,  685,  760,  828,
     887,  936,  975, 1004, 1022, 1024, 1016, 998,  970,  932,
     884,  828,  764,  693,  616,  534,  448,  358,  265,  171,
      75,  -21, -118, -213, -308, -400, -489, -574, -654, -728,
    -796, -856, -909, -953, -988,-1013,-1024,-1024,-1013, -993,
    -963, -923, -874, -818, -753, -682, -604, -521, -432, -339,
};
/* cos = sin shifted by 15 entries */

static int sine(int idx) {
    idx = ((idx % 60) + 60) % 60;
    return sin_table[idx];
}
static int cosine(int idx) {
    return sine(idx + 15);
}

/* RGB565 alpha blend: fg over bg with alpha 0..15 */
static uint16_t blend565(uint16_t bg, uint16_t fg, uint8_t alpha) {
    if (alpha == 0) return bg;
    if (alpha >= 15) return fg;
    uint8_t inv = 15 - alpha;
    uint16_t r = ((fg >> 11) * alpha + (bg >> 11) * inv) / 15;
    uint16_t g = (((fg >> 5) & 0x3F) * alpha + ((bg >> 5) & 0x3F) * inv) / 15;
    uint16_t b = ((fg & 0x1F) * alpha + (bg & 0x1F) * inv) / 15;
    return (r << 11) | (g << 5) | b;
}

/* Draw anti-aliased line (Xiaolin Wu's algorithm simplified for tile rendering) */
static void draw_line_aa(uint16_t *buf, uint16_t buf_w,
                         int x0, int y0, int x1, int y1,
                         int tile_y, int tile_h, uint16_t color, uint8_t thickness) {
    /* Bresenham with sub-pixel anti-aliasing */
    int dx = x1 - x0;
    int dy = y1 - y0;
    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;

    int steep = dy > dx;
    if (steep) {
        int t;
        t = x0; x0 = y0; y0 = t;
        t = x1; x1 = y1; y1 = t;
    }

    if (x0 > x1) {
        int t;
        t = x0; x0 = x1; x1 = t;
        t = y0; y0 = y1; y1 = t;
    }

    dx = x1 - x0;
    dy = y1 - y0;
    int gradient_num = dy;
    int gradient_den = dx ? dx : 1;

    /* Walk along major axis */
    for (int x = x0; x <= x1; x++) {
        /* y position with sub-pixel precision (fixed-point ×256) */
        int y_fp = y0 * 256 + (x - x0) * gradient_num * 256 / gradient_den;
        int y_int = y_fp >> 8;
        int y_frac = y_fp & 0xFF;

        /* Draw pixels with thickness */
        for (int t = -(thickness / 2); t <= thickness / 2; t++) {
            int py0 = y_int + t;
            int py1 = py0 + 1;
            int px = x;

            if (steep) {
                /* Swap back */
                int a = py0, b = py1;
                py0 = px; py1 = px;
                px = a;
                int px1 = b;

                /* Pixel 1 */
                int sy = py0 - tile_y;
                if (sy >= 0 && sy < tile_h && px >= 0 && px < (int)buf_w) {
                    uint8_t alpha = 15 - (y_frac * 15 / 256);
                    buf[sy * buf_w + px] = blend565(buf[sy * buf_w + px], color, alpha);
                }
                /* Pixel 2 */
                sy = py1 - tile_y;
                if (sy >= 0 && sy < tile_h && px1 >= 0 && px1 < (int)buf_w) {
                    uint8_t alpha = y_frac * 15 / 256;
                    buf[sy * buf_w + px1] = blend565(buf[sy * buf_w + px1], color, alpha);
                }
            } else {
                /* Pixel 1 */
                int sy = py0 - tile_y;
                if (sy >= 0 && sy < tile_h && px >= 0 && px < (int)buf_w) {
                    uint8_t alpha = 15 - (y_frac * 15 / 256);
                    buf[sy * buf_w + px] = blend565(buf[sy * buf_w + px], color, alpha);
                }
                /* Pixel 2 */
                sy = py1 - tile_y;
                if (sy >= 0 && sy < tile_h && px >= 0 && px < (int)buf_w) {
                    uint8_t alpha = y_frac * 15 / 256;
                    buf[sy * buf_w + px] = blend565(buf[sy * buf_w + px], color, alpha);
                }
            }
        }
    }
}

/* Draw filled circle for clock center */
static void draw_dot(uint16_t *buf, uint16_t buf_w,
                     int cx, int cy, int r,
                     int tile_y, int tile_h, uint16_t color) {
    for (int dy = -r; dy <= r; dy++) {
        int sy = cy + dy - tile_y;
        if (sy < 0 || sy >= tile_h) continue;
        for (int dx = -r; dx <= r; dx++) {
            int px = cx + dx;
            if (px < 0 || px >= (int)buf_w) continue;
            if (dx * dx + dy * dy <= r * r)
                buf[sy * buf_w + px] = color;
        }
    }
}

/* Draw hour markers */
static void draw_markers(uint16_t *buf, uint16_t buf_w,
                         int tile_y, int tile_h) {
    for (int i = 0; i < 12; i++) {
        int idx = i * 5; /* 60 entries / 12 hours = 5 per hour */
        int inner = 105;
        int outer = 115;
        if (i % 3 == 0) { inner = 100; outer = 115; } /* Larger at 12/3/6/9 */

        int x0 = CX + sine(idx) * inner / 1024;
        int y0 = CY - cosine(idx) * inner / 1024;
        int x1 = CX + sine(idx) * outer / 1024;
        int y1 = CY - cosine(idx) * outer / 1024;

        draw_line_aa(buf, buf_w, x0, y0, x1, y1, tile_y, tile_h,
                     (i % 3 == 0) ? WHITE : GRAY, (i % 3 == 0) ? 2 : 0);
    }
}

static uint8_t a_hour, a_min, a_sec;
static char a_date_str[12]; /* "12 Mar" */
static char a_bat_str[5];

static void analog_format(void) {
    uint8_t wd, mo, d;
    uint16_t y;
    uint32_t epoch = rtc_get_time();
    rtc_decompose(epoch, &a_hour, &a_min, &a_sec, &y, &mo, &d, &wd);

    static const char *mn[] = {"Jan","Feb","Mar","Apr","May","Jun",
                                "Jul","Aug","Sep","Oct","Nov","Dec"};
    char *p = a_date_str;
    if (d >= 10) *p++ = '0' + d / 10;
    *p++ = '0' + d % 10;
    *p++ = ' ';
    const char *m = mn[mo - 1];
    *p++ = m[0]; *p++ = m[1]; *p++ = m[2];
    *p = 0;

    uint8_t pct = battery_percent();
    if (pct >= 100) { a_bat_str[0]='1'; a_bat_str[1]='0'; a_bat_str[2]='0'; a_bat_str[3]='%'; a_bat_str[4]=0; }
    else { a_bat_str[0] = pct >= 10 ? '0'+pct/10 : ' '; a_bat_str[1] = '0'+pct%10; a_bat_str[2] = '%'; a_bat_str[3] = 0; }
}

void watchface_analog_init(void) { analog_format(); }
void watchface_analog_update(void) { analog_format(); }

void watchface_analog_draw(uint16_t *buf, uint16_t y, uint16_t h) {
    gradient_fill_v(buf, W, h, BG_TOP, BG_BOT, y, H);

    /* Hour markers */
    draw_markers(buf, W, y, h);

    /* Hour hand: shorter, thicker */
    int h_idx = (a_hour % 12) * 5 + a_min / 12; /* 0-59 for sin table */
    int hx = CX + sine(h_idx) * 60 / 1024;
    int hy = CY - cosine(h_idx) * 60 / 1024;
    draw_line_aa(buf, W, CX, CY, hx, hy, y, h, WHITE, 2);

    /* Minute hand: longer, thinner */
    int mx = CX + sine(a_min) * 90 / 1024;
    int my = CY - cosine(a_min) * 90 / 1024;
    draw_line_aa(buf, W, CX, CY, mx, my, y, h, WHITE, 1);

    /* Second hand: longest, thinnest, red */
    int sx = CX + sine(a_sec) * 100 / 1024;
    int sy_val = CY - cosine(a_sec) * 100 / 1024;
    draw_line_aa(buf, W, CX, CY, sx, sy_val, y, h, RED, 0);

    /* Center dot */
    draw_dot(buf, W, CX, CY, 4, y, h, WHITE);

    /* Date: below center */
    int dw = font_measure_small(a_date_str);
    font_draw_small(buf, W, (W - dw) / 2, 170, y, h, a_date_str, GRAY);

    /* Battery: top-right */
    font_draw_small(buf, W, 195, 5, y, h, a_bat_str, GREEN);
}
