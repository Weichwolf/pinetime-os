#include <assert.h>
#include <stdio.h>
#include <stdint.h>

/* Test UI state machine logic without hardware */

enum screen_id {
    SCREEN_WATCHFACE = 0,
    SCREEN_APP_LAUNCHER,
    SCREEN_QUICK_SETTINGS,
    SCREEN_COUNT
};

/* Gesture codes */
#define GESTURE_SWIPE_DOWN  1
#define GESTURE_SWIPE_UP    2
#define GESTURE_SWIPE_LEFT  3
#define GESTURE_SWIPE_RIGHT 4
#define GESTURE_TAP         5

/* Simplified UI state machine (mirrors ui.c logic) */
static uint8_t current_screen;

static void ui_handle_gesture(uint8_t gesture) {
    switch (current_screen) {
    case SCREEN_WATCHFACE:
        if (gesture == GESTURE_SWIPE_UP)
            current_screen = SCREEN_APP_LAUNCHER;
        else if (gesture == GESTURE_SWIPE_DOWN)
            current_screen = SCREEN_QUICK_SETTINGS;
        break;
    case SCREEN_APP_LAUNCHER:
        if (gesture == GESTURE_SWIPE_DOWN)
            current_screen = SCREEN_WATCHFACE;
        break;
    case SCREEN_QUICK_SETTINGS:
        if (gesture == GESTURE_SWIPE_UP)
            current_screen = SCREEN_WATCHFACE;
        break;
    }
}

static void test_watchface_to_launcher(void) {
    current_screen = SCREEN_WATCHFACE;
    ui_handle_gesture(GESTURE_SWIPE_UP);
    assert(current_screen == SCREEN_APP_LAUNCHER);
}

static void test_launcher_back_to_watchface(void) {
    current_screen = SCREEN_APP_LAUNCHER;
    ui_handle_gesture(GESTURE_SWIPE_DOWN);
    assert(current_screen == SCREEN_WATCHFACE);
}

static void test_watchface_to_quick_settings(void) {
    current_screen = SCREEN_WATCHFACE;
    ui_handle_gesture(GESTURE_SWIPE_DOWN);
    assert(current_screen == SCREEN_QUICK_SETTINGS);
}

static void test_quick_settings_back(void) {
    current_screen = SCREEN_QUICK_SETTINGS;
    ui_handle_gesture(GESTURE_SWIPE_UP);
    assert(current_screen == SCREEN_WATCHFACE);
}

static void test_no_op_gestures(void) {
    /* Swipe left/right on watchface should do nothing (yet) */
    current_screen = SCREEN_WATCHFACE;
    ui_handle_gesture(GESTURE_SWIPE_LEFT);
    assert(current_screen == SCREEN_WATCHFACE);
    ui_handle_gesture(GESTURE_SWIPE_RIGHT);
    assert(current_screen == SCREEN_WATCHFACE);
    ui_handle_gesture(GESTURE_TAP);
    assert(current_screen == SCREEN_WATCHFACE);
}

static void test_launcher_ignores_wrong_gesture(void) {
    current_screen = SCREEN_APP_LAUNCHER;
    ui_handle_gesture(GESTURE_SWIPE_UP);
    assert(current_screen == SCREEN_APP_LAUNCHER);
    ui_handle_gesture(GESTURE_SWIPE_LEFT);
    assert(current_screen == SCREEN_APP_LAUNCHER);
}

int main(void) {
    test_watchface_to_launcher();
    test_launcher_back_to_watchface();
    test_watchface_to_quick_settings();
    test_quick_settings_back();
    test_no_op_gestures();
    test_launcher_ignores_wrong_gesture();
    printf("ui: all tests passed\n");
    return 0;
}
