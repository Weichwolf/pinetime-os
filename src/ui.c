#include <stdint.h>

/* Screen IDs */
enum screen_id {
    SCREEN_WATCHFACE = 0,
    SCREEN_APP_LAUNCHER,
    SCREEN_QUICK_SETTINGS,
    SCREEN_NOTIFICATIONS,
    SCREEN_STEPS,
    SCREEN_HEARTRATE,
    SCREEN_FLASHLIGHT,
    SCREEN_SETTINGS,
    SCREEN_MUSIC,
    SCREEN_PADDLE,
    SCREEN_PAINT,
    SCREEN_COUNT
};

/* Screen callbacks */
typedef void (*screen_draw_fn)(uint16_t *buf, uint16_t y, uint16_t h);
typedef void (*screen_init_fn)(void);

typedef struct {
    screen_draw_fn draw;
    screen_init_fn init;
    screen_init_fn exit; /* Called when leaving screen */
} screen_t;

/* External screens */
extern void watchface_draw_tile(uint16_t *buf, uint16_t y, uint16_t h);
extern void watchface_init(void);
extern void watchface_update(void);

extern void notify_draw(uint16_t *buf, uint16_t y, uint16_t h);
extern void notify_init(void);
extern void notify_scroll_up(void);
extern void notify_scroll_down(void);
extern uint8_t notify_animate(void);

extern void steps_draw(uint16_t *buf, uint16_t y, uint16_t h);
extern void steps_init(void);

extern void hr_screen_draw(uint16_t *buf, uint16_t y, uint16_t h);
extern void hr_screen_init(void);
extern void hr_screen_exit(void);

extern void flashlight_draw(uint16_t *buf, uint16_t y, uint16_t h);
extern void flashlight_init(void);
extern void flashlight_exit(void);

extern void settings_draw(uint16_t *buf, uint16_t y, uint16_t h);
extern void settings_init(void);

extern void music_draw(uint16_t *buf, uint16_t y, uint16_t h);
extern void music_init(void);
extern void music_handle_gesture(uint8_t gesture);

extern void paddle_draw(uint16_t *buf, uint16_t y, uint16_t h);
extern void paddle_init(void);
extern void paddle_handle_gesture(uint8_t gesture);
extern void paddle_tick(void);

extern void paint_draw(uint16_t *buf, uint16_t y, uint16_t h);
extern void paint_init(void);
extern void paint_handle_gesture(uint8_t gesture);

/* Watchface selection */
extern void watchface_next_face(void);
extern void flash_save_settings(void);

/* Gradient + font */
extern void gradient_fill_v(uint16_t *buf, uint16_t w, uint16_t h,
                            uint16_t c_top, uint16_t c_bot,
                            uint16_t y_off, uint16_t y_total);
extern int font_draw_small(uint16_t *buf, uint16_t buf_w,
                           int x, int y, int tile_y, int tile_h,
                           const char *str, uint16_t color);
extern int font_measure_small(const char *str);

/* Render API */
extern void render_frame(void (*draw_tile)(uint16_t *buf, uint16_t y, uint16_t h));

/* --- App Launcher --- */
#define LAUNCHER_ITEM_COUNT 8
static const char *launcher_items[] = {
    "Notifications", "Steps", "Heart Rate", "Music",
    "Paddle", "Paint", "Flashlight", "Settings"
};
static const uint8_t launcher_targets[] = {
    SCREEN_NOTIFICATIONS, SCREEN_STEPS, SCREEN_HEARTRATE,
    SCREEN_MUSIC, SCREEN_PADDLE, SCREEN_PAINT, SCREEN_FLASHLIGHT, SCREEN_SETTINGS
};
static uint8_t launcher_sel;

static void launcher_draw(uint16_t *buf, uint16_t y, uint16_t h) {
    gradient_fill_v(buf, 240, h, 0x0208, 0x2000, y, 240);

    const char *title = "Apps";
    int tw = font_measure_small(title);
    font_draw_small(buf, 240, (240 - tw) / 2, 15, y, h, title, 0xFFFF);

    for (int i = 0; i < LAUNCHER_ITEM_COUNT; i++) {
        uint16_t color = (i == launcher_sel) ? 0x07FF : 0xBDF7; /* cyan if selected */
        int iy = 50 + i * 30;
        font_draw_small(buf, 240, 30, iy, y, h, launcher_items[i], color);
        if (i == launcher_sel)
            font_draw_small(buf, 240, 10, iy, y, h, ">", color);
    }
}

static void launcher_init(void) { launcher_sel = 0; }

/* --- Quick Settings --- */
extern void settings_brightness_up(void);
extern void settings_brightness_down(void);

static void qsettings_draw(uint16_t *buf, uint16_t y, uint16_t h) {
    gradient_fill_v(buf, 240, h, 0x4000, 0x4208, y, 240);

    const char *title = "Quick Settings";
    int tw = font_measure_small(title);
    font_draw_small(buf, 240, (240 - tw) / 2, 30, y, h, title, 0xFFFF);

    font_draw_small(buf, 240, 20, 80, y, h, "Swipe L/R: Brightness", 0xBDF7);
    font_draw_small(buf, 240, 20, 120, y, h, "Swipe Up: Back", 0xBDF7);
}

static void qsettings_init(void) { }

/* --- Screen Table --- */
static const screen_t screens[] = {
    [SCREEN_WATCHFACE]      = { watchface_draw_tile, watchface_init,    0 },
    [SCREEN_APP_LAUNCHER]   = { launcher_draw,       launcher_init,     0 },
    [SCREEN_QUICK_SETTINGS] = { qsettings_draw,      qsettings_init,   0 },
    [SCREEN_NOTIFICATIONS]  = { notify_draw,          notify_init,       0 },
    [SCREEN_STEPS]          = { steps_draw,           steps_init,        0 },
    [SCREEN_HEARTRATE]      = { hr_screen_draw,       hr_screen_init,    hr_screen_exit },
    [SCREEN_FLASHLIGHT]     = { flashlight_draw,      flashlight_init,   flashlight_exit },
    [SCREEN_SETTINGS]       = { settings_draw,        settings_init,     0 },
    [SCREEN_MUSIC]          = { music_draw,           music_init,        0 },
    [SCREEN_PADDLE]         = { paddle_draw,          paddle_init,       0 },
    [SCREEN_PAINT]          = { paint_draw,           paint_init,        0 },
};

/* Transition state */
#define TRANS_STEP  48  /* pixels per frame (must be multiple of TILE_H=16) */
#define TRANS_END   240

static screen_draw_fn trans_old_draw;
static screen_draw_fn trans_new_draw;
static uint16_t trans_offset;   /* 0..240 */
static int8_t   trans_dir;      /* +1 = up (new from bottom), -1 = down (new from top) */

static void transition_draw_tile(uint16_t *buf, uint16_t y, uint16_t h) {
    if (trans_dir > 0) {
        /* SWIPE_UP: old scrolls up, new enters from bottom */
        uint16_t split = TRANS_END - trans_offset;
        if (y + h <= split)
            trans_old_draw(buf, y, h);
        else if (y >= split)
            trans_new_draw(buf, y - split, h);
        else
            trans_old_draw(buf, y, h); /* boundary tile — show old */
    } else {
        /* SWIPE_DOWN: old scrolls down, new enters from top */
        if (y + h <= trans_offset)
            trans_new_draw(buf, TRANS_END - trans_offset + y, h);
        else if (y >= trans_offset)
            trans_old_draw(buf, y, h);
        else
            trans_old_draw(buf, y, h);
    }
}

/* UI state */
static uint8_t current_screen;
static uint8_t prev_screen;
static uint8_t screen_dirty;

void ui_init(void) {
    current_screen = SCREEN_WATCHFACE;
    prev_screen = SCREEN_WATCHFACE;
    screen_dirty = 1;
}

uint8_t ui_current_screen(void) {
    return current_screen;
}

static void ui_switch_dir(uint8_t screen, int8_t dir) {
    if (screen >= SCREEN_COUNT) return;
    /* Start transition */
    trans_old_draw = screens[current_screen].draw;
    trans_dir = dir;
    trans_offset = TRANS_STEP; /* first frame already offset */
    /* Switch screen state */
    if (screens[current_screen].exit)
        screens[current_screen].exit();
    prev_screen = current_screen;
    current_screen = screen;
    if (screens[screen].init)
        screens[screen].init();
    trans_new_draw = screens[current_screen].draw;
    screen_dirty = 1;
}

static void ui_switch(uint8_t screen) {
    ui_switch_dir(screen, 1);
}

static void ui_back(void) {
    if (current_screen == SCREEN_WATCHFACE) return;
    uint8_t target = SCREEN_WATCHFACE;
    if (current_screen >= SCREEN_NOTIFICATIONS && prev_screen == SCREEN_APP_LAUNCHER)
        target = SCREEN_APP_LAUNCHER;
    ui_switch_dir(target, -1);
}

void ui_handle_gesture(uint8_t gesture) {
    switch (current_screen) {
    case SCREEN_WATCHFACE:
        if (gesture == 2) /* SWIPE_UP */
            ui_switch_dir(SCREEN_APP_LAUNCHER, 1);
        else if (gesture == 1) /* SWIPE_DOWN */
            ui_switch_dir(SCREEN_QUICK_SETTINGS, -1);
        else if (gesture == 3 || gesture == 4) { /* SWIPE_LEFT/RIGHT — cycle watchface */
            watchface_next_face();
            watchface_update();
            flash_save_settings();
            screen_dirty = 1;
        }
        break;

    case SCREEN_APP_LAUNCHER:
        if (gesture == 1) /* SWIPE_DOWN — back to watchface */
            ui_switch_dir(SCREEN_WATCHFACE, -1);
        else if (gesture == 2) { /* SWIPE_UP — scroll down */
            if (launcher_sel < LAUNCHER_ITEM_COUNT - 1) {
                launcher_sel++;
                screen_dirty = 1;
            }
        } else if (gesture == 5) { /* TAP — select */
            ui_switch(launcher_targets[launcher_sel]);
        } else if (gesture == 3) { /* SWIPE_LEFT — prev item */
            if (launcher_sel > 0) { launcher_sel--; screen_dirty = 1; }
        } else if (gesture == 4) { /* SWIPE_RIGHT — next item */
            if (launcher_sel < LAUNCHER_ITEM_COUNT - 1) { launcher_sel++; screen_dirty = 1; }
        }
        break;

    case SCREEN_QUICK_SETTINGS:
        if (gesture == 2) /* SWIPE_UP */
            ui_switch_dir(SCREEN_WATCHFACE, 1);
        else if (gesture == 4) { /* SWIPE_RIGHT */
            settings_brightness_up();
            screen_dirty = 1;
        } else if (gesture == 3) { /* SWIPE_LEFT */
            settings_brightness_down();
            screen_dirty = 1;
        }
        break;

    case SCREEN_MUSIC:
        if (gesture == 1) /* SWIPE_DOWN = back */
            ui_back();
        else {
            music_handle_gesture(gesture);
            screen_dirty = 1;
        }
        break;

    case SCREEN_PADDLE:
        if (gesture == 1) /* SWIPE_DOWN = back */
            ui_back();
        else {
            paddle_handle_gesture(gesture);
            screen_dirty = 1;
        }
        break;

    case SCREEN_PAINT:
        if (gesture == 1) /* SWIPE_DOWN = back */
            ui_back();
        else {
            paint_handle_gesture(gesture);
            screen_dirty = 1;
        }
        break;

    case SCREEN_NOTIFICATIONS:
        if (gesture == 1) /* SWIPE_DOWN = back */
            ui_back();
        else if (gesture == 2) { /* SWIPE_UP = scroll down */
            notify_scroll_down();
            screen_dirty = 1;
        } else if (gesture == 3 || gesture == 4) { /* SWIPE_LEFT/RIGHT = scroll up */
            notify_scroll_up();
            screen_dirty = 1;
        }
        break;

    default:
        /* All app screens: swipe down = back */
        if (gesture == 1)
            ui_back();
        break;
    }
}

void ui_render(void) {
    if (!screen_dirty) return;
    screen_dirty = 0;

    if (trans_offset > 0 && trans_offset < TRANS_END) {
        /* Transition in progress */
        render_frame(transition_draw_tile);
        trans_offset += TRANS_STEP;
        if (trans_offset >= TRANS_END) {
            trans_offset = 0; /* Transition complete */
        }
        screen_dirty = 1; /* Keep rendering until done */
    } else {
        /* Animate scroll before rendering */
        if (current_screen == SCREEN_NOTIFICATIONS && notify_animate())
            screen_dirty = 1;
        render_frame(screens[current_screen].draw);
    }
}

void ui_mark_dirty(void) {
    screen_dirty = 1;
}
