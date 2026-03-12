#include <stdint.h>

/* External APIs */
extern void gradient_fill_v(uint16_t *buf, uint16_t w, uint16_t h,
                            uint16_t c_top, uint16_t c_bot,
                            uint16_t y_off, uint16_t y_total);
extern int font_draw_small(uint16_t *buf, uint16_t buf_w,
                           int x, int y, int tile_y, int tile_h,
                           const char *str, uint16_t color);
extern int font_draw_big(uint16_t *buf, uint16_t buf_w,
                         int x, int y, int tile_y, int tile_h,
                         const char *str, uint16_t color);
extern int font_measure_small(const char *str);
extern int font_measure_big(const char *str);
extern void render_fill(uint16_t *buf, uint16_t color, uint32_t pixels);

/* Sensor APIs */
extern uint32_t accel_get_steps(void);
extern void accel_read_steps(void);
extern uint8_t hr_get_bpm(void);
extern uint8_t hr_is_enabled(void);
extern void hr_sample(void);

/* Backlight */
extern void gpio_backlight_set(uint8_t level);
extern void flash_set_brightness(uint8_t level);
extern void flash_save_settings(void);

/* Watchface */
extern uint8_t watchface_get_face(void);
extern void watchface_set_face(uint8_t id);

/* Icons */
extern void icon_heart(uint16_t *buf, uint16_t buf_w,
                       int x, int y, int tile_y, int tile_h, uint16_t color);
extern void icon_steps(uint16_t *buf, uint16_t buf_w,
                       int x, int y, int tile_y, int tile_h, uint16_t color);

#define W 240
#define H 240
#define WHITE 0xFFFF
#define GRAY  0xBDF7
#define GREEN 0x07E0
#define RED   0xF800

/* --- Helper: format number to string --- */
static void uint_to_str(uint32_t v, char *buf, int min_digits) {
    char tmp[12];
    int len = 0;
    if (v == 0) { tmp[len++] = '0'; }
    else { while (v) { tmp[len++] = '0' + v % 10; v /= 10; } }
    while (len < min_digits) tmp[len++] = '0';
    /* Reverse */
    for (int i = 0; i < len; i++) buf[i] = tmp[len - 1 - i];
    buf[len] = 0;
}

/* ======== Steps Screen ======== */
#define STEPS_BG_TOP  0x0208
#define STEPS_BG_BOT  0x0410

static char steps_str[12];

void steps_init(void) {
    accel_read_steps();
    uint_to_str(accel_get_steps(), steps_str, 1);
}

void steps_update(void) {
    accel_read_steps();
    uint_to_str(accel_get_steps(), steps_str, 1);
}

void steps_draw(uint16_t *buf, uint16_t y, uint16_t h) {
    gradient_fill_v(buf, W, h, STEPS_BG_TOP, STEPS_BG_BOT, y, H);

    const char *title = "Steps";
    int tw = font_measure_small(title);
    int tx = (W - tw) / 2;
    icon_steps(buf, W, tx - 14, 38, y, h, GREEN);
    font_draw_small(buf, W, tx, 40, y, h, title, GRAY);

    int sw = font_measure_big(steps_str);
    font_draw_big(buf, W, (W - sw) / 2, 90, y, h, steps_str, GREEN);
}

/* ======== Heart Rate Screen ======== */
#define HR_BG_TOP  0x4000
#define HR_BG_BOT  0x2000

static char hr_str[8];
static uint8_t hr_screen_active;

void hr_screen_init(void) {
    hr_screen_active = 1;
    uint8_t bpm = hr_get_bpm();
    if (bpm > 0)
        uint_to_str(bpm, hr_str, 1);
    else {
        hr_str[0] = '-'; hr_str[1] = '-'; hr_str[2] = 0;
    }
}

void hr_screen_update(void) {
    hr_sample();
    uint8_t bpm = hr_get_bpm();
    if (bpm > 0)
        uint_to_str(bpm, hr_str, 1);
}

void hr_screen_exit(void) {
    hr_screen_active = 0;
}

void hr_screen_draw(uint16_t *buf, uint16_t y, uint16_t h) {
    gradient_fill_v(buf, W, h, HR_BG_TOP, HR_BG_BOT, y, H);

    const char *title = "Heart Rate";
    int tw = font_measure_small(title);
    int tx = (W - tw) / 2;
    icon_heart(buf, W, tx - 15, 39, y, h, RED);
    font_draw_small(buf, W, tx, 40, y, h, title, GRAY);

    int hw = font_measure_big(hr_str);
    font_draw_big(buf, W, (W - hw) / 2, 90, y, h, hr_str, RED);

    const char *unit = "BPM";
    int uw = font_measure_small(unit);
    font_draw_small(buf, W, (W - uw) / 2, 150, y, h, unit, GRAY);
}

/* ======== Flashlight Screen ======== */
void flashlight_init(void) {
    gpio_backlight_set(3); /* Max brightness */
}

void flashlight_exit(void) {
    gpio_backlight_set(2); /* Restore normal */
}

void flashlight_draw(uint16_t *buf, uint16_t y, uint16_t h) {
    (void)y;
    render_fill(buf, WHITE, W * h);
}

/* ======== Settings Screen ======== */
#define SETTINGS_BG_TOP 0x2104
#define SETTINGS_BG_BOT 0x1082

static uint8_t brightness_level = 2;

void settings_init(void) { }

static const char *face_names[] = { "Digital", "Analog" };

void settings_draw(uint16_t *buf, uint16_t y, uint16_t h) {
    gradient_fill_v(buf, W, h, SETTINGS_BG_TOP, SETTINGS_BG_BOT, y, H);

    const char *title = "Settings";
    int tw = font_measure_small(title);
    font_draw_small(buf, W, (W - tw) / 2, 30, y, h, title, WHITE);

    /* Brightness */
    font_draw_small(buf, W, 20, 80, y, h, "Brightness", GRAY);
    char bstr[2] = { '0' + brightness_level, 0 };
    font_draw_small(buf, W, 200, 80, y, h, bstr, WHITE);

    /* Watchface */
    font_draw_small(buf, W, 20, 120, y, h, "Watchface", GRAY);
    font_draw_small(buf, W, 160, 120, y, h, face_names[watchface_get_face()], WHITE);
}

void settings_brightness_up(void) {
    if (brightness_level < 3) {
        brightness_level++;
        gpio_backlight_set(brightness_level);
        flash_set_brightness(brightness_level);
        flash_save_settings();
    }
}

void settings_brightness_down(void) {
    if (brightness_level > 0) {
        brightness_level--;
        gpio_backlight_set(brightness_level);
        flash_set_brightness(brightness_level);
        flash_save_settings();
    }
}
