#include <stdint.h>

/* Screen IDs */
enum screen_id {
    SCREEN_WATCHFACE = 0,
    SCREEN_APP_LAUNCHER,
    SCREEN_QUICK_SETTINGS,
    SCREEN_COUNT
};

/* Screen callbacks */
typedef void (*screen_draw_fn)(uint16_t *buf, uint16_t y, uint16_t h);
typedef void (*screen_init_fn)(void);
typedef void (*screen_event_fn)(uint8_t gesture);

typedef struct {
    screen_draw_fn draw;
    screen_init_fn init;
    screen_event_fn event;
} screen_t;

/* External screen implementations */
extern void watchface_draw_tile(uint16_t *buf, uint16_t y, uint16_t h);
extern void watchface_init(void);
extern void watchface_update(void);

/* Forward declarations for placeholder screens */
static void launcher_draw(uint16_t *buf, uint16_t y, uint16_t h);
static void launcher_init(void);
static void qsettings_draw(uint16_t *buf, uint16_t y, uint16_t h);
static void qsettings_init(void);

/* Gradient + font for placeholder screens */
extern void gradient_fill_v(uint16_t *buf, uint16_t w, uint16_t h,
                            uint16_t c_top, uint16_t c_bot,
                            uint16_t y_off, uint16_t y_total);
extern int font_draw_small(uint16_t *buf, uint16_t buf_w,
                           int x, int y, int tile_y, int tile_h,
                           const char *str, uint16_t color);
extern int font_measure_small(const char *str);

/* Render API */
extern void render_frame(void (*draw_tile)(uint16_t *buf, uint16_t y, uint16_t h));

/* Screen table */
static const screen_t screens[] = {
    [SCREEN_WATCHFACE]      = { watchface_draw_tile, watchface_init,  0 },
    [SCREEN_APP_LAUNCHER]   = { launcher_draw,       launcher_init,   0 },
    [SCREEN_QUICK_SETTINGS] = { qsettings_draw,      qsettings_init,  0 },
};

/* UI state */
static uint8_t current_screen;
static uint8_t screen_dirty;

void ui_init(void) {
    current_screen = SCREEN_WATCHFACE;
    screen_dirty = 1;
}

uint8_t ui_current_screen(void) {
    return current_screen;
}

static void ui_switch(uint8_t screen) {
    if (screen >= SCREEN_COUNT) return;
    current_screen = screen;
    if (screens[screen].init)
        screens[screen].init();
    screen_dirty = 1;
}

void ui_handle_gesture(uint8_t gesture) {
    switch (current_screen) {
    case SCREEN_WATCHFACE:
        if (gesture == 2) /* SWIPE_UP */
            ui_switch(SCREEN_APP_LAUNCHER);
        else if (gesture == 1) /* SWIPE_DOWN */
            ui_switch(SCREEN_QUICK_SETTINGS);
        break;

    case SCREEN_APP_LAUNCHER:
        if (gesture == 1) /* SWIPE_DOWN */
            ui_switch(SCREEN_WATCHFACE);
        break;

    case SCREEN_QUICK_SETTINGS:
        if (gesture == 2) /* SWIPE_UP */
            ui_switch(SCREEN_WATCHFACE);
        break;
    }
}

void ui_render(void) {
    if (!screen_dirty) return;
    screen_dirty = 0;
    render_frame(screens[current_screen].draw);
}

void ui_mark_dirty(void) {
    screen_dirty = 1;
}

screen_draw_fn ui_get_draw_fn(void) {
    return screens[current_screen].draw;
}

/* --- App Launcher (placeholder) --- */
#define COLOR_LAUNCHER_TOP  0x0208  /* dark teal */
#define COLOR_LAUNCHER_BOT  0x2000  /* dark green */
#define COLOR_TEXT          0xFFFF

static void launcher_draw(uint16_t *buf, uint16_t y, uint16_t h) {
    gradient_fill_v(buf, 240, h, COLOR_LAUNCHER_TOP, COLOR_LAUNCHER_BOT, y, 240);
    const char *title = "App Launcher";
    int tw = font_measure_small(title);
    font_draw_small(buf, 240, (240 - tw) / 2, 110, y, h, title, COLOR_TEXT);
}

static void launcher_init(void) { }

/* --- Quick Settings (placeholder) --- */
#define COLOR_QS_TOP  0x4000  /* dark red */
#define COLOR_QS_BOT  0x4208  /* dark warm */

static void qsettings_draw(uint16_t *buf, uint16_t y, uint16_t h) {
    gradient_fill_v(buf, 240, h, COLOR_QS_TOP, COLOR_QS_BOT, y, 240);
    const char *title = "Quick Settings";
    int tw = font_measure_small(title);
    font_draw_small(buf, 240, (240 - tw) / 2, 110, y, h, title, COLOR_TEXT);
}

static void qsettings_init(void) { }
