#include <assert.h>
#include <stdio.h>
#include <stdint.h>

/* Screen IDs (mirror ui.c) */
enum screen_id {
    SCREEN_WATCHFACE = 0,
    SCREEN_APP_LAUNCHER,
    SCREEN_HRVIEW,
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

/* Gesture codes */
#define SWIPE_DOWN  1
#define SWIPE_UP    2
#define SWIPE_LEFT  3
#define SWIPE_RIGHT 4
#define TAP         5

/* Watchface selection state */
static uint8_t watchface_face;
#define WATCHFACE_COUNT 2

/* Launcher state (mirrors ui.c grid logic) */
#define LAUNCHER_PER_PAGE 6
#define LAUNCHER_APP_COUNT 8
#define LAUNCHER_PAGES ((LAUNCHER_APP_COUNT + LAUNCHER_PER_PAGE - 1) / LAUNCHER_PER_PAGE)

static const uint8_t launcher_screens[] = {
    SCREEN_NOTIFICATIONS, SCREEN_STEPS, SCREEN_HEARTRATE,
    SCREEN_MUSIC, SCREEN_PADDLE, SCREEN_PAINT, SCREEN_FLASHLIGHT, SCREEN_SETTINGS
};

static uint8_t current_screen;
static uint8_t prev_screen;
static uint8_t launcher_page;
static uint8_t hrview_page;

static void ui_switch(uint8_t s) { prev_screen = current_screen; current_screen = s; }

static void ui_back(void) {
    if (current_screen == SCREEN_WATCHFACE) return;
    uint8_t target = SCREEN_WATCHFACE;
    if (current_screen >= SCREEN_NOTIFICATIONS && prev_screen == SCREEN_APP_LAUNCHER)
        target = SCREEN_APP_LAUNCHER;
    ui_switch(target);
}

/* Simulate tap at grid position → app index */
static int tap_index;

static void ui_handle(uint8_t g) {
    switch (current_screen) {
    case SCREEN_WATCHFACE:
        if (g == SWIPE_UP) ui_switch(SCREEN_APP_LAUNCHER);
        else if (g == SWIPE_DOWN) ui_switch(SCREEN_NOTIFICATIONS);
        else if (g == SWIPE_RIGHT) ui_switch(SCREEN_HRVIEW);
        else if (g == SWIPE_LEFT)
            watchface_face = (watchface_face + 1) % WATCHFACE_COUNT;
        break;
    case SCREEN_APP_LAUNCHER:
        if (g == SWIPE_DOWN) ui_switch(SCREEN_WATCHFACE);
        else if (g == SWIPE_UP) launcher_page = (launcher_page + 1) % LAUNCHER_PAGES;
        else if (g == TAP && tap_index >= 0 && tap_index < LAUNCHER_APP_COUNT)
            ui_switch(launcher_screens[tap_index]);
        break;
    case SCREEN_HRVIEW:
        if (g == SWIPE_DOWN) ui_switch(SCREEN_WATCHFACE);
        else if (g == SWIPE_RIGHT) hrview_page = (hrview_page + 1) % 5;
        else if (g == SWIPE_LEFT) hrview_page = (hrview_page + 4) % 5;
        break;
    case SCREEN_NOTIFICATIONS:
        if (g == SWIPE_DOWN && prev_screen == SCREEN_APP_LAUNCHER) ui_back();
        else if (g == SWIPE_UP && prev_screen == SCREEN_WATCHFACE) ui_switch(SCREEN_WATCHFACE);
        break;
    default:
        if (g == SWIPE_DOWN) ui_back();
        break;
    }
}

static void reset(void) {
    current_screen = SCREEN_WATCHFACE;
    prev_screen = SCREEN_WATCHFACE;
    launcher_page = 0;
    watchface_face = 0;
    hrview_page = 0;
    tap_index = -1;
}

static void test_navigation_basic(void) {
    reset();
    ui_handle(SWIPE_UP);
    assert(current_screen == SCREEN_APP_LAUNCHER);
    ui_handle(SWIPE_DOWN);
    assert(current_screen == SCREEN_WATCHFACE);

    /* Swipe Down → Notifications */
    ui_handle(SWIPE_DOWN);
    assert(current_screen == SCREEN_NOTIFICATIONS);
    ui_handle(SWIPE_UP);
    assert(current_screen == SCREEN_WATCHFACE);

    /* Swipe Right → HR View */
    ui_handle(SWIPE_RIGHT);
    assert(current_screen == SCREEN_HRVIEW);
    ui_handle(SWIPE_DOWN);
    assert(current_screen == SCREEN_WATCHFACE);
}

static void test_hrview_pages(void) {
    reset();
    ui_handle(SWIPE_RIGHT); /* → HR View page 0 */
    assert(current_screen == SCREEN_HRVIEW);
    assert(hrview_page == 0);

    ui_handle(SWIPE_RIGHT); /* page 1 */
    assert(hrview_page == 1);
    ui_handle(SWIPE_RIGHT); /* page 2 */
    assert(hrview_page == 2);
    ui_handle(SWIPE_RIGHT); /* page 3 */
    assert(hrview_page == 3);
    ui_handle(SWIPE_RIGHT); /* page 4 */
    assert(hrview_page == 4);
    ui_handle(SWIPE_RIGHT); /* wraps to page 0 */
    assert(hrview_page == 0);

    /* Swipe left wraps backwards */
    ui_handle(SWIPE_LEFT);
    assert(hrview_page == 4);
}

static void test_launcher_tap(void) {
    reset();
    ui_handle(SWIPE_UP); /* → launcher */

    tap_index = 0; /* Notifications */
    ui_handle(TAP);
    assert(current_screen == SCREEN_NOTIFICATIONS);

    ui_handle(SWIPE_DOWN); /* Back → launcher */
    assert(current_screen == SCREEN_APP_LAUNCHER);
}

static void test_launcher_paging(void) {
    reset();
    ui_handle(SWIPE_UP); /* → launcher */
    assert(launcher_page == 0);

    ui_handle(SWIPE_UP); /* Page 2 */
    assert(launcher_page == 1);

    ui_handle(SWIPE_UP); /* Wraps to page 0 */
    assert(launcher_page == 0);

    /* Go to page 1, tap app (index 6 = Flashlight) */
    ui_handle(SWIPE_UP);
    tap_index = 6;
    ui_handle(TAP);
    assert(current_screen == SCREEN_FLASHLIGHT);
}

static void test_all_apps_accessible(void) {
    for (int i = 0; i < LAUNCHER_APP_COUNT; i++) {
        reset();
        ui_handle(SWIPE_UP);
        /* Go to correct page */
        if (i >= LAUNCHER_PER_PAGE) {
            ui_handle(SWIPE_UP);
        }
        tap_index = i;
        ui_handle(TAP);
        assert(current_screen == launcher_screens[i]);
        ui_handle(SWIPE_DOWN);
        assert(current_screen == SCREEN_APP_LAUNCHER);
    }
}

static void test_watchface_cycle(void) {
    reset();
    assert(watchface_face == 0);
    ui_handle(SWIPE_LEFT);
    assert(current_screen == SCREEN_WATCHFACE);
    assert(watchface_face == 1);
    ui_handle(SWIPE_LEFT);
    assert(current_screen == SCREEN_WATCHFACE);
    assert(watchface_face == 0);
}

static void test_no_ops(void) {
    reset();
    ui_handle(TAP);
    assert(current_screen == SCREEN_WATCHFACE);
}

int main(void) {
    test_navigation_basic();
    test_hrview_pages();
    test_launcher_tap();
    test_launcher_paging();
    test_all_apps_accessible();
    test_watchface_cycle();
    test_no_ops();
    printf("ui: all tests passed\n");
    return 0;
}
