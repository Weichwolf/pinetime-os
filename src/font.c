#include <stdint.h>

/* Glyph structure (same as generated fonts) */
typedef struct {
    uint8_t ch;
    uint8_t w;
    uint8_t h;
    const uint8_t *data;
} font_glyph_t;

/* Font tables (generated) */
extern const font_glyph_t font_big_glyphs[];
extern const font_glyph_t font_small_glyphs[];

#define FONT_BIG_COUNT   11
#define FONT_SMALL_COUNT 69

static const font_glyph_t *find_glyph(const font_glyph_t *glyphs, int count, char ch) {
    for (int i = 0; i < count; i++)
        if (glyphs[i].ch == (uint8_t)ch)
            return &glyphs[i];
    return 0;
}

/* Alpha-blend a 4-bit alpha glyph onto a RGB565 tile buffer.
   fg_color = text color. Background comes from existing buffer content. */
static void blend_glyph(uint16_t *buf, uint16_t buf_w,
                         int x0, int y0, int tile_y, int tile_h,
                         const font_glyph_t *g, uint16_t fg_color) {
    uint16_t fg_r = (fg_color >> 11) & 0x1F;
    uint16_t fg_g = (fg_color >> 5)  & 0x3F;
    uint16_t fg_b =  fg_color        & 0x1F;

    for (int gy = 0; gy < g->h; gy++) {
        int screen_y = y0 + gy;
        int buf_y = screen_y - tile_y;
        if (buf_y < 0 || buf_y >= tile_h) continue;

        for (int gx = 0; gx < g->w; gx++) {
            int screen_x = x0 + gx;
            if (screen_x < 0 || screen_x >= buf_w) continue;

            /* 4-bit alpha: 2 pixels per byte, high nibble first */
            int byte_idx = gy * ((g->w + 1) / 2) + gx / 2;
            uint8_t alpha;
            if (gx & 1)
                alpha = g->data[byte_idx] & 0x0F;
            else
                alpha = (g->data[byte_idx] >> 4) & 0x0F;

            if (!alpha) continue;

            uint16_t *px = &buf[buf_y * buf_w + screen_x];

            if (alpha == 0x0F) {
                *px = fg_color;
                continue;
            }

            /* Blend: out = fg * alpha + bg * (15 - alpha) */
            uint16_t bg = *px;
            uint16_t bg_r = (bg >> 11) & 0x1F;
            uint16_t bg_g = (bg >> 5)  & 0x3F;
            uint16_t bg_b =  bg        & 0x1F;

            uint16_t r = (fg_r * alpha + bg_r * (15 - alpha) + 7) / 15;
            uint16_t g = (fg_g * alpha + bg_g * (15 - alpha) + 7) / 15;
            uint16_t b = (fg_b * alpha + bg_b * (15 - alpha) + 7) / 15;

            *px = (r << 11) | (g << 5) | b;
        }
    }
}

/* Draw a string with the big font. Returns pixel width consumed. */
int font_draw_big(uint16_t *buf, uint16_t buf_w,
                  int x, int y, int tile_y, int tile_h,
                  const char *str, uint16_t color) {
    int start_x = x;
    while (*str) {
        const font_glyph_t *g = find_glyph(font_big_glyphs, FONT_BIG_COUNT, *str);
        if (g) {
            blend_glyph(buf, buf_w, x, y, tile_y, tile_h, g, color);
            x += g->w + 1;
        } else {
            x += 12; /* space for unknown char */
        }
        str++;
    }
    return x - start_x;
}

/* Draw a string with the small font. Returns pixel width consumed. */
int font_draw_small(uint16_t *buf, uint16_t buf_w,
                    int x, int y, int tile_y, int tile_h,
                    const char *str, uint16_t color) {
    int start_x = x;
    while (*str) {
        const font_glyph_t *g = find_glyph(font_small_glyphs, FONT_SMALL_COUNT, *str);
        if (g) {
            blend_glyph(buf, buf_w, x, y, tile_y, tile_h, g, color);
            x += g->w + 1;
        } else {
            x += 4;
        }
        str++;
    }
    return x - start_x;
}

/* Measure string width without drawing */
int font_measure_big(const char *str) {
    int w = 0;
    while (*str) {
        const font_glyph_t *g = find_glyph(font_big_glyphs, FONT_BIG_COUNT, *str);
        w += g ? g->w + 1 : 12;
        str++;
    }
    return w > 0 ? w - 1 : 0; /* Remove trailing spacing */
}

int font_measure_small(const char *str) {
    int w = 0;
    while (*str) {
        const font_glyph_t *g = find_glyph(font_small_glyphs, FONT_SMALL_COUNT, *str);
        w += g ? g->w + 1 : 4;
        str++;
    }
    return w > 0 ? w - 1 : 0;
}
