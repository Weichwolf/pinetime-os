#include <stdint.h>

extern void gradient_fill_v(uint16_t *buf, uint16_t w, uint16_t h,
                            uint16_t c_top, uint16_t c_bot,
                            uint16_t y_off, uint16_t y_total);
extern int font_draw_small(uint16_t *buf, uint16_t buf_w,
                           int x, int y, int tile_y, int tile_h,
                           const char *str, uint16_t color);
extern int font_measure_small(const char *str);
extern void ui_mark_dirty(void);

#define W 240
#define H 240

#define PADDLE_W    40
#define PADDLE_H    6
#define PADDLE_Y    220
#define BALL_R      4
#define BALL_SPEED  3
#define CPU_SPEED   2

#define WHITE  0xFFFF
#define GRAY   0x8410
#define CYAN   0x07FF
#define RED    0xF800
#define GREEN  0x07E0
#define BG_TOP 0x0008
#define BG_BOT 0x1008

/* Game state */
static int16_t player_x;   /* Player paddle center x */
static int16_t cpu_x;      /* CPU paddle center x */
static int16_t ball_x, ball_y;
static int8_t  ball_dx, ball_dy;
static uint8_t player_score, cpu_score;
static uint8_t game_over;
static uint8_t paused;

static void paddle_rect(uint16_t *buf, uint16_t buf_w,
                        int x, int y, int w, int h,
                        int tile_y, int tile_h, uint16_t color) {
    for (int dy = 0; dy < h; dy++) {
        int sy = y + dy - tile_y;
        if (sy < 0 || sy >= tile_h) continue;
        for (int dx = 0; dx < w; dx++) {
            int px = x + dx;
            if (px >= 0 && px < (int)buf_w)
                buf[sy * buf_w + px] = color;
        }
    }
}

static void reset_ball(void) {
    ball_x = W / 2;
    ball_y = H / 2;
    ball_dx = BALL_SPEED;
    ball_dy = BALL_SPEED;
}

void paddle_init(void) {
    player_x = W / 2;
    cpu_x = W / 2;
    player_score = 0;
    cpu_score = 0;
    game_over = 0;
    paused = 0;
    reset_ball();
}

void paddle_tick(void) {
    if (game_over || paused) return;

    /* Move ball */
    ball_x += ball_dx;
    ball_y += ball_dy;

    /* Wall bounce (left/right) */
    if (ball_x <= BALL_R) { ball_x = BALL_R; ball_dx = -ball_dx; }
    if (ball_x >= W - BALL_R) { ball_x = W - BALL_R; ball_dx = -ball_dx; }

    /* Player paddle collision (bottom) */
    if (ball_dy > 0 && ball_y >= PADDLE_Y - BALL_R &&
        ball_x >= player_x - PADDLE_W / 2 && ball_x <= player_x + PADDLE_W / 2) {
        ball_dy = -ball_dy;
        ball_y = PADDLE_Y - BALL_R;
        /* Angle based on hit position */
        int offset = ball_x - player_x;
        ball_dx = offset / 6;
        if (ball_dx == 0) ball_dx = (ball_x > W / 2) ? 1 : -1;
    }

    /* CPU paddle collision (top) */
    if (ball_dy < 0 && ball_y <= 20 + PADDLE_H + BALL_R &&
        ball_x >= cpu_x - PADDLE_W / 2 && ball_x <= cpu_x + PADDLE_W / 2) {
        ball_dy = -ball_dy;
        ball_y = 20 + PADDLE_H + BALL_R;
    }

    /* Score: ball past paddle */
    if (ball_y >= H) {
        cpu_score++;
        if (cpu_score >= 5) game_over = 1;
        else reset_ball();
    }
    if (ball_y <= 0) {
        player_score++;
        if (player_score >= 5) game_over = 1;
        else reset_ball();
    }

    /* CPU AI: track ball */
    if (cpu_x < ball_x - 5) cpu_x += CPU_SPEED;
    else if (cpu_x > ball_x + 5) cpu_x -= CPU_SPEED;

    /* Clamp */
    if (cpu_x < PADDLE_W / 2) cpu_x = PADDLE_W / 2;
    if (cpu_x > W - PADDLE_W / 2) cpu_x = W - PADDLE_W / 2;

    ui_mark_dirty();
}

void paddle_handle_gesture(uint8_t gesture) {
    if (game_over) {
        if (gesture == 5) { /* TAP = restart */
            paddle_init();
            ui_mark_dirty();
        }
        return;
    }
    if (gesture == 3) { /* SWIPE_LEFT */
        player_x -= 30;
        if (player_x < PADDLE_W / 2) player_x = PADDLE_W / 2;
        ui_mark_dirty();
    } else if (gesture == 4) { /* SWIPE_RIGHT */
        player_x += 30;
        if (player_x > W - PADDLE_W / 2) player_x = W - PADDLE_W / 2;
        ui_mark_dirty();
    } else if (gesture == 5) { /* TAP = pause/unpause */
        paused = !paused;
        ui_mark_dirty();
    }
}

void paddle_draw(uint16_t *buf, uint16_t y, uint16_t h) {
    gradient_fill_v(buf, W, h, BG_TOP, BG_BOT, y, H);

    /* CPU paddle (top) */
    paddle_rect(buf, W, cpu_x - PADDLE_W / 2, 20, PADDLE_W, PADDLE_H,
                y, h, RED);

    /* Player paddle (bottom) */
    paddle_rect(buf, W, player_x - PADDLE_W / 2, PADDLE_Y, PADDLE_W, PADDLE_H,
                y, h, CYAN);

    /* Ball */
    for (int dy = -BALL_R; dy <= BALL_R; dy++) {
        int sy = ball_y + dy - (int)y;
        if (sy < 0 || sy >= (int)h) continue;
        for (int dx = -BALL_R; dx <= BALL_R; dx++) {
            int px = ball_x + dx;
            if (px < 0 || px >= W) continue;
            if (dx * dx + dy * dy <= BALL_R * BALL_R)
                buf[sy * W + px] = WHITE;
        }
    }

    /* Center line */
    for (int x = 0; x < W; x += 8)
        paddle_rect(buf, W, x, H / 2, 4, 1, y, h, GRAY);

    /* Score */
    char score[4];
    score[0] = '0' + cpu_score;
    score[1] = 0;
    font_draw_small(buf, W, 115, 100, y, h, score, RED);

    score[0] = '0' + player_score;
    font_draw_small(buf, W, 115, 130, y, h, score, CYAN);

    if (game_over) {
        const char *msg = player_score >= 5 ? "You Win!" : "Game Over";
        int mw = font_measure_small(msg);
        font_draw_small(buf, W, (W - mw) / 2, 110, y, h, msg, GREEN);
        const char *tap = "Tap to restart";
        int tw = font_measure_small(tap);
        font_draw_small(buf, W, (W - tw) / 2, 140, y, h, tap, GRAY);
    } else if (paused) {
        const char *msg = "Paused";
        int mw = font_measure_small(msg);
        font_draw_small(buf, W, (W - mw) / 2, 110, y, h, msg, WHITE);
    }
}
