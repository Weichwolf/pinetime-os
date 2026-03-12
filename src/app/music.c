#include <stdint.h>

extern void gradient_fill_v(uint16_t *buf, uint16_t w, uint16_t h,
                            uint16_t c_top, uint16_t c_bot,
                            uint16_t y_off, uint16_t y_total);
extern int font_draw_small(uint16_t *buf, uint16_t buf_w,
                           int x, int y, int tile_y, int tile_h,
                           const char *str, uint16_t color);
extern int font_measure_small(const char *str);
extern void ble_notify(uint16_t handle, const uint8_t *data, uint8_t len);
extern void ui_mark_dirty(void);

#define W 240
#define H 240
#define WHITE  0xFFFF
#define GRAY   0xBDF7
#define CYAN   0x07FF
#define GREEN  0x07E0

/* Music state — written by BLE service */
static char track_name[48];
static char artist_name[48];
static uint8_t playing;

void music_set_track(const char *name) {
    int i = 0;
    while (name[i] && i < 47) { track_name[i] = name[i]; i++; }
    track_name[i] = 0;
    ui_mark_dirty();
}

void music_set_artist(const char *name) {
    int i = 0;
    while (name[i] && i < 47) { artist_name[i] = name[i]; i++; }
    artist_name[i] = 0;
    ui_mark_dirty();
}

void music_set_playing(uint8_t state) {
    playing = state;
    ui_mark_dirty();
}

uint8_t music_is_playing(void) { return playing; }

void music_init(void) {
    track_name[0] = 0;
    artist_name[0] = 0;
    playing = 0;
}

/* Music control commands sent to companion via BLE notification */
#define MUSIC_CMD_PLAY   0x00
#define MUSIC_CMD_PAUSE  0x01
#define MUSIC_CMD_NEXT   0x03
#define MUSIC_CMD_PREV   0x04

/* Music control handle in GATT table */
#define MUSIC_CONTROL_HANDLE 0x1C

void music_send_command(uint8_t cmd) {
    ble_notify(MUSIC_CONTROL_HANDLE, &cmd, 1);
}

void music_handle_gesture(uint8_t gesture) {
    /* 5=tap: play/pause, 3=left: prev, 4=right: next */
    if (gesture == 5) {
        music_send_command(playing ? MUSIC_CMD_PAUSE : MUSIC_CMD_PLAY);
    } else if (gesture == 3) {
        music_send_command(MUSIC_CMD_PREV);
    } else if (gesture == 4) {
        music_send_command(MUSIC_CMD_NEXT);
    }
}

void music_draw(uint16_t *buf, uint16_t y, uint16_t h) {
    gradient_fill_v(buf, W, h, 0x2010, 0x0808, y, H);

    const char *title = "Music";
    int tw = font_measure_small(title);
    font_draw_small(buf, W, (W - tw) / 2, 15, y, h, title, WHITE);

    if (track_name[0]) {
        int nw = font_measure_small(track_name);
        font_draw_small(buf, W, (W - nw) / 2, 60, y, h, track_name, CYAN);
    } else {
        const char *no = "No track";
        int nw = font_measure_small(no);
        font_draw_small(buf, W, (W - nw) / 2, 60, y, h, no, GRAY);
    }

    if (artist_name[0]) {
        int aw = font_measure_small(artist_name);
        font_draw_small(buf, W, (W - aw) / 2, 90, y, h, artist_name, GRAY);
    }

    const char *status = playing ? "Playing" : "Paused";
    int sw = font_measure_small(status);
    font_draw_small(buf, W, (W - sw) / 2, 130, y, h, status, GREEN);

    font_draw_small(buf, W, 20, 180, y, h, "Tap: Play/Pause", GRAY);
    font_draw_small(buf, W, 20, 200, y, h, "Swipe L/R: Prev/Next", GRAY);
}
