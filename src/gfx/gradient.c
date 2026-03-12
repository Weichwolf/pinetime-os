#include <stdint.h>

/* RGB565: RRRRR GGGGGG BBBBB */
#define R5(c) (((c) >> 11) & 0x1F)
#define G6(c) (((c) >> 5)  & 0x3F)
#define B5(c) ((c)         & 0x1F)
#define RGB565(r, g, b) (((r) << 11) | ((g) << 5) | (b))

uint16_t gradient_lerp(uint16_t c0, uint16_t c1, uint8_t t) {
    /* t: 0-255, linear interpolation in RGB565 component space */
    uint32_t r = (R5(c0) * (255 - t) + R5(c1) * t + 127) / 255;
    uint32_t g = (G6(c0) * (255 - t) + G6(c1) * t + 127) / 255;
    uint32_t b = (B5(c0) * (255 - t) + B5(c1) * t + 127) / 255;
    return RGB565(r, g, b);
}

void gradient_fill_v(uint16_t *buf, uint16_t w, uint16_t h,
                     uint16_t c_top, uint16_t c_bot,
                     uint16_t y_off, uint16_t y_total) {
    /* Vertical gradient: each row gets one color based on y position */
    for (uint16_t y = 0; y < h; y++) {
        uint8_t t = ((uint32_t)(y_off + y) * 255 + (y_total >> 1)) / y_total;
        uint16_t color = gradient_lerp(c_top, c_bot, t);
        uint16_t *row = buf + y * w;
        for (uint16_t x = 0; x < w; x++)
            row[x] = color;
    }
}

void gradient_fill_h(uint16_t *buf, uint16_t w, uint16_t h,
                     uint16_t c_left, uint16_t c_right) {
    /* Horizontal gradient */
    for (uint16_t x = 0; x < w; x++) {
        uint8_t t = ((uint32_t)x * 255 + (w >> 1)) / w;
        uint16_t color = gradient_lerp(c_left, c_right, t);
        for (uint16_t y = 0; y < h; y++)
            buf[y * w + x] = color;
    }
}
