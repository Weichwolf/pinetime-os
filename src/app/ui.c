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
extern uint8_t notify_has_new(void);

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

/* Touch coordinates for TAP */
extern uint16_t touch_x(void);
extern uint16_t touch_y(void);

/* Launcher icons */
typedef void (*icon_draw_fn)(uint16_t *buf, uint16_t buf_w,
                             int x, int y, int tile_y, int tile_h, uint16_t color);
extern void icon_bell(uint16_t *buf, uint16_t buf_w,
                      int x, int y, int tile_y, int tile_h, uint16_t color);
extern void icon_steps(uint16_t *buf, uint16_t buf_w,
                       int x, int y, int tile_y, int tile_h, uint16_t color);
extern void icon_heart(uint16_t *buf, uint16_t buf_w,
                       int x, int y, int tile_y, int tile_h, uint16_t color);
extern void icon_music(uint16_t *buf, uint16_t buf_w,
                       int x, int y, int tile_y, int tile_h, uint16_t color);
extern void icon_paddle(uint16_t *buf, uint16_t buf_w,
                        int x, int y, int tile_y, int tile_h, uint16_t color);
extern void icon_paint(uint16_t *buf, uint16_t buf_w,
                       int x, int y, int tile_y, int tile_h, uint16_t color);
extern void icon_flash(uint16_t *buf, uint16_t buf_w,
                       int x, int y, int tile_y, int tile_h, uint16_t color);
extern void icon_gear(uint16_t *buf, uint16_t buf_w,
                      int x, int y, int tile_y, int tile_h, uint16_t color);

/* --- App Launcher: 3×2 Icon Grid with Paging --- */
#define LAUNCHER_COLS       3
#define LAUNCHER_ROWS       2
#define LAUNCHER_PER_PAGE   (LAUNCHER_COLS * LAUNCHER_ROWS)
#define LAUNCHER_APP_COUNT  8

typedef struct {
    const char *label;
    icon_draw_fn icon;
    uint16_t color;
    uint8_t screen;
} launcher_app_t;

static const launcher_app_t launcher_apps[] = {
    { "Notify",  icon_bell,   0x07FF, SCREEN_NOTIFICATIONS },
    { "Steps",   icon_steps,  0x07E0, SCREEN_STEPS },
    { "HR",      icon_heart,  0xF800, SCREEN_HEARTRATE },
    { "Music",   icon_music,  0xFD20, SCREEN_MUSIC },
    { "Paddle",  icon_paddle, 0x07FF, SCREEN_PADDLE },
    { "Paint",   icon_paint,  0xF81F, SCREEN_PAINT },
    { "Flash",   icon_flash,  0xFFE0, SCREEN_FLASHLIGHT },
    { "Setup",   icon_gear,   0xBDF7, SCREEN_SETTINGS },
};

static uint8_t launcher_page;
#define LAUNCHER_PAGES ((LAUNCHER_APP_COUNT + LAUNCHER_PER_PAGE - 1) / LAUNCHER_PER_PAGE)

/* Grid layout: 3 cols × 2 rows, 80×100 cells, 20px top margin */
#define GRID_X0     0
#define GRID_Y0     20
#define CELL_W      80
#define CELL_H      100
#define ICON_SIZE   20

static void launcher_draw(uint16_t *buf, uint16_t y, uint16_t h) {
    gradient_fill_v(buf, 240, h, 0x0208, 0x2000, y, 240);

    uint8_t base = launcher_page * LAUNCHER_PER_PAGE;
    for (int i = 0; i < LAUNCHER_PER_PAGE; i++) {
        uint8_t idx = base + i;
        if (idx >= LAUNCHER_APP_COUNT) break;
        const launcher_app_t *app = &launcher_apps[idx];

        int col = i % LAUNCHER_COLS;
        int row = i / LAUNCHER_COLS;
        int cx = GRID_X0 + col * CELL_W + CELL_W / 2;
        int cy = GRID_Y0 + row * CELL_H + 30;

        /* Icon centered in cell */
        app->icon(buf, 240, cx - ICON_SIZE / 2, cy, y, h, app->color);

        /* Label below icon */
        int lw = font_measure_small(app->label);
        font_draw_small(buf, 240, cx - lw / 2, cy + ICON_SIZE + 6, y, h,
                        app->label, 0xBDF7);
    }

    /* Page indicator dots */
    if (LAUNCHER_PAGES > 1) {
        int dx = 240 / 2 - (LAUNCHER_PAGES * 6) / 2;
        for (int p = 0; p < LAUNCHER_PAGES; p++) {
            uint16_t dc = (p == launcher_page) ? 0xFFFF : 0x4208;
            /* 4×4 dot */
            for (int dy = 0; dy < 4; dy++) {
                int sy = 230 + dy - (int)y;
                if (sy < 0 || sy >= (int)h) continue;
                for (int ddx = 0; ddx < 4; ddx++)
                    buf[sy * 240 + dx + p * 10 + ddx] = dc;
            }
        }
    }
}

static void launcher_init(void) { launcher_page = 0; }

/* Map TAP coordinates to app index, -1 if none */
static int launcher_tap_index(uint16_t tx, uint16_t ty) {
    if (ty < GRID_Y0 || ty >= GRID_Y0 + LAUNCHER_ROWS * CELL_H) return -1;
    int col = (tx - GRID_X0) / CELL_W;
    int row = (ty - GRID_Y0) / CELL_H;
    if (col < 0 || col >= LAUNCHER_COLS || row < 0 || row >= LAUNCHER_ROWS) return -1;
    int idx = launcher_page * LAUNCHER_PER_PAGE + row * LAUNCHER_COLS + col;
    if (idx >= LAUNCHER_APP_COUNT) return -1;
    return idx;
}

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
            ui_switch_dir(SCREEN_NOTIFICATIONS, -1);
        else if (gesture == 4) /* SWIPE_RIGHT */
            ui_switch_dir(SCREEN_QUICK_SETTINGS, 1);
        else if (gesture == 3) { /* SWIPE_LEFT — cycle watchface */
            watchface_next_face();
            watchface_update();
            flash_save_settings();
            screen_dirty = 1;
        }
        break;

    case SCREEN_APP_LAUNCHER:
        if (gesture == 1) /* SWIPE_DOWN — back to watchface */
            ui_switch_dir(SCREEN_WATCHFACE, -1);
        else if (gesture == 2) { /* SWIPE_UP — next page */
            if (launcher_page < LAUNCHER_PAGES - 1) {
                launcher_page++;
                screen_dirty = 1;
            }
        } else if (gesture == 5) { /* TAP — select by coordinates */
            int idx = launcher_tap_index(touch_x(), touch_y());
            if (idx >= 0)
                ui_switch(launcher_apps[idx].screen);
        }
        break;

    case SCREEN_QUICK_SETTINGS:
        if (gesture == 3) /* SWIPE_LEFT — back to watchface */
            ui_switch_dir(SCREEN_WATCHFACE, -1);
        else if (gesture == 2) { /* SWIPE_UP */
            settings_brightness_up();
            screen_dirty = 1;
        } else if (gesture == 1) { /* SWIPE_DOWN */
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
        if (gesture == 1 && prev_screen == SCREEN_APP_LAUNCHER) {
            ui_back(); /* SWIPE_DOWN = back to launcher */
        } else if (gesture == 2) {
            if (prev_screen == SCREEN_WATCHFACE)
                ui_switch_dir(SCREEN_WATCHFACE, 1); /* SWIPE_UP = back to watchface */
            else {
                notify_scroll_down();
                screen_dirty = 1;
            }
        } else if (gesture == 1) { /* SWIPE_DOWN = scroll down */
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

void ui_handle_button(void) {
    if (current_screen != SCREEN_WATCHFACE)
        ui_switch_dir(SCREEN_WATCHFACE, -1);
}

void ui_mark_dirty(void) {
    screen_dirty = 1;
}

void ui_check_notifications(void) {
    if (notify_has_new())
        ui_switch_dir(SCREEN_NOTIFICATIONS, -1); /* Slide in from top */
}
