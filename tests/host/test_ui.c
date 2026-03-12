#include <assert.h>
#include <stdio.h>
#include <stdint.h>

/* Screen IDs (mirror ui.c) */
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

/* Gesture codes */
#define SWIPE_DOWN  1
#define SWIPE_UP    2
#define SWIPE_LEFT  3
#define SWIPE_RIGHT 4
#define TAP         5

/* Watchface selection state (mirrors watchface.c) */
static uint8_t watchface_face;
#define WATCHFACE_COUNT 2

/* Simplified UI state machine (mirrors ui.c logic) */
static uint8_t current_screen;
static uint8_t prev_screen;
static uint8_t launcher_sel;

#define LAUNCHER_ITEM_COUNT 8
static const uint8_t launcher_targets[] = {
    SCREEN_NOTIFICATIONS, SCREEN_STEPS, SCREEN_HEARTRATE,
    SCREEN_MUSIC, SCREEN_PADDLE, SCREEN_PAINT, SCREEN_FLASHLIGHT, SCREEN_SETTINGS
};

static void ui_switch(uint8_t s) { prev_screen = current_screen; current_screen = s; }

static void ui_back(void) {
    if (current_screen == SCREEN_WATCHFACE) return;
    uint8_t target = SCREEN_WATCHFACE;
    if (current_screen >= SCREEN_NOTIFICATIONS && prev_screen == SCREEN_APP_LAUNCHER)
        target = SCREEN_APP_LAUNCHER;
    ui_switch(target);
}

static void ui_handle(uint8_t g) {
    switch (current_screen) {
    case SCREEN_WATCHFACE:
        if (g == SWIPE_UP) ui_switch(SCREEN_APP_LAUNCHER);
        else if (g == SWIPE_DOWN) ui_switch(SCREEN_QUICK_SETTINGS);
        else if (g == SWIPE_LEFT || g == SWIPE_RIGHT)
            watchface_face = (watchface_face + 1) % WATCHFACE_COUNT;
        break;
    case SCREEN_APP_LAUNCHER:
        if (g == SWIPE_DOWN) ui_switch(SCREEN_WATCHFACE);
        else if (g == TAP) ui_switch(launcher_targets[launcher_sel]);
        else if (g == SWIPE_UP && launcher_sel < LAUNCHER_ITEM_COUNT - 1) launcher_sel++;
        break;
    case SCREEN_QUICK_SETTINGS:
        if (g == SWIPE_UP) ui_switch(SCREEN_WATCHFACE);
        break;
    default:
        if (g == SWIPE_DOWN) ui_back();
        break;
    }
}

static void reset(void) { current_screen = SCREEN_WATCHFACE; prev_screen = SCREEN_WATCHFACE; launcher_sel = 0; watchface_face = 0; }

static void test_navigation_basic(void) {
    reset();
    ui_handle(SWIPE_UP);
    assert(current_screen == SCREEN_APP_LAUNCHER);
    ui_handle(SWIPE_DOWN);
    assert(current_screen == SCREEN_WATCHFACE);

    ui_handle(SWIPE_DOWN);
    assert(current_screen == SCREEN_QUICK_SETTINGS);
    ui_handle(SWIPE_UP);
    assert(current_screen == SCREEN_WATCHFACE);
}

static void test_launcher_select(void) {
    reset();
    ui_handle(SWIPE_UP); /* → launcher */
    assert(launcher_sel == 0);

    ui_handle(TAP); /* Select Notifications */
    assert(current_screen == SCREEN_NOTIFICATIONS);

    ui_handle(SWIPE_DOWN); /* Back from notifications → launcher */
    assert(current_screen == SCREEN_APP_LAUNCHER);
}

static void test_launcher_scroll_and_select(void) {
    reset();
    ui_handle(SWIPE_UP); /* → launcher */
    launcher_sel = 0;

    ui_handle(SWIPE_UP); /* Scroll to index 1 */
    assert(launcher_sel == 1);

    ui_handle(TAP); /* Select Steps */
    assert(current_screen == SCREEN_STEPS);

    ui_handle(SWIPE_DOWN); /* Back → launcher */
    assert(current_screen == SCREEN_APP_LAUNCHER);
}

static void test_all_apps_accessible(void) {
    for (int i = 0; i < LAUNCHER_ITEM_COUNT; i++) {
        reset();
        ui_handle(SWIPE_UP);
        launcher_sel = i;
        ui_handle(TAP);
        assert(current_screen == launcher_targets[i]);
        ui_handle(SWIPE_DOWN);
        assert(current_screen == SCREEN_APP_LAUNCHER);
    }
}

static void test_watchface_cycle(void) {
    reset();
    assert(watchface_face == 0); /* Digital */
    ui_handle(SWIPE_LEFT);
    assert(current_screen == SCREEN_WATCHFACE);
    assert(watchface_face == 1); /* Analog */
    ui_handle(SWIPE_RIGHT);
    assert(current_screen == SCREEN_WATCHFACE);
    assert(watchface_face == 0); /* Back to Digital */
}

static void test_no_ops(void) {
    reset();
    ui_handle(TAP);
    assert(current_screen == SCREEN_WATCHFACE);
}

int main(void) {
    test_navigation_basic();
    test_launcher_select();
    test_launcher_scroll_and_select();
    test_all_apps_accessible();
    test_watchface_cycle();
    test_no_ops();
    printf("ui: all tests passed\n");
    return 0;
}
