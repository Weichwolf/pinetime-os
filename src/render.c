#include "nrf52.h"
#include <stdint.h>
#include <string.h>

#define DISPLAY_W   240
#define DISPLAY_H   240
#define TILE_H      16
#define TILE_BYTES  (DISPLAY_W * TILE_H * 2) /* 7680 */
#define TILE_COUNT  (DISPLAY_H / TILE_H)     /* 15 */

extern void display_set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1);
extern void display_send_pixels(const uint8_t *data, uint32_t len);
extern void display_send_pixels_dma(const uint8_t *data, uint32_t len);
extern int spi_dma_done(void);
extern void spi_wait(void);

/* Performance counters */
#define PERF_TIMER TIMER1_BASE

static uint32_t perf_frame_us;     /* Last frame time in microseconds */
static uint32_t perf_frame_count;

static void perf_init(void) {
    TIMER_MODE(PERF_TIMER) = 0;        /* Timer mode */
    TIMER_BITMODE(PERF_TIMER) = 3;     /* 32-bit */
    TIMER_PRESCALER(PERF_TIMER) = 4;   /* 16MHz / 2^4 = 1MHz → 1µs per tick */
    TIMER_TASKS_START(PERF_TIMER) = 1;
    perf_frame_us = 0;
    perf_frame_count = 0;
}

static uint32_t perf_capture(void) {
    TIMER_TASKS_CAPTURE(PERF_TIMER, 0) = 1;
    return TIMER_CC(PERF_TIMER, 0);
}

/* Double-buffered tile buffers */
static uint16_t tile_buf[2][DISPLAY_W * TILE_H];
static int active_buf;

/* Byte-swap for SPI (ST7789 expects big-endian RGB565) */
static void swap_bytes(uint16_t *buf, uint32_t count) {
    for (uint32_t i = 0; i < count; i++) {
        uint16_t v = buf[i];
        buf[i] = (v >> 8) | (v << 8);
    }
}

/* Public API */
uint16_t *render_tile_buffer(void) {
    return tile_buf[active_buf];
}

uint16_t render_tile_width(void) { return DISPLAY_W; }
uint16_t render_tile_height(void) { return TILE_H; }
uint16_t render_tile_count(void) { return TILE_COUNT; }

void render_init(void) {
    active_buf = 0;
    memset(tile_buf, 0, sizeof(tile_buf));
    perf_init();
}

void render_flush_tile(uint16_t tile_idx) {
    uint16_t y0 = tile_idx * TILE_H;
    uint16_t y1 = y0 + TILE_H - 1;

    /* Byte-swap for big-endian SPI */
    swap_bytes(tile_buf[active_buf], DISPLAY_W * TILE_H);

    /* Set window and send pixels (blocking for now) */
    display_set_window(0, y0, DISPLAY_W - 1, y1);
    display_send_pixels((const uint8_t *)tile_buf[active_buf], TILE_BYTES);

    /* Swap buffer for next tile */
    active_buf ^= 1;
}

void render_frame(void (*draw_tile)(uint16_t *buf, uint16_t y, uint16_t h)) {
    uint32_t t0 = perf_capture();
    for (uint16_t i = 0; i < TILE_COUNT; i++) {
        uint16_t *buf = tile_buf[active_buf];
        uint16_t y = i * TILE_H;

        /* CPU renders into active buffer */
        draw_tile(buf, y, TILE_H);

        /* Send tile to display */
        render_flush_tile(i);
    }
    uint32_t t1 = perf_capture();
    perf_frame_us = t1 - t0;
    perf_frame_count++;
}

uint32_t render_get_frame_us(void) { return perf_frame_us; }
uint32_t render_get_frame_count(void) { return perf_frame_count; }

/* Utility: fill tile buffer with solid color */
void render_fill(uint16_t *buf, uint16_t color, uint32_t pixels) {
    for (uint32_t i = 0; i < pixels; i++)
        buf[i] = color;
}

void render_fill_rect(uint16_t *buf, uint16_t buf_w,
                      uint16_t x, uint16_t y, uint16_t w, uint16_t h,
                      uint16_t color) {
    for (uint16_t dy = 0; dy < h; dy++) {
        uint16_t *row = buf + (y + dy) * buf_w + x;
        for (uint16_t dx = 0; dx < w; dx++)
            row[dx] = color;
    }
}
