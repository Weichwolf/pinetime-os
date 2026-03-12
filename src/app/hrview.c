/* Health data visualization — 5 pages, swipe right to cycle
 * Page 0: Live PPG Oscilloscope
 * Page 1: FFT Frequency Spectrum
 * Page 2: Spectrogram (Waterfall)
 * Page 3: 4h HR Timeline
 * Page 4: HRV Analysis (RMSSD + Poincaré)
 */
#include <stdint.h>

extern void gradient_fill_v(uint16_t *buf, uint16_t w, uint16_t h,
                            uint16_t c_top, uint16_t c_bot,
                            uint16_t y_off, uint16_t y_total);
extern int font_draw_small(uint16_t *buf, uint16_t buf_w,
                           int x, int y, int tile_y, int tile_h,
                           const char *str, uint16_t color);
extern int font_measure_small(const char *str);

/* HR data */
extern uint8_t hr_get_bpm(void);
extern uint8_t hr_is_enabled(void);
extern void hr_set_continuous(uint8_t on);
extern const uint32_t *hr_ppg_ring(void);
extern uint8_t hr_ppg_ring_idx(void);
extern const uint16_t *hr_rr_buf(void);
extern uint8_t hr_rr_count(void);
extern uint8_t hr_rr_write_idx(void);
extern const uint8_t *hr_bpm_hist(void);
extern uint8_t hr_bpm_hist_count(void);
extern uint8_t hr_bpm_hist_write_idx(void);

#define W 240
#define H 240
#define NUM_PAGES 5
#define HEADER_H 22
#define CONTENT_Y HEADER_H

static uint8_t page;

/* --- Sin table: sin(2πk/128) for k=0..127 --- */
#define FFT_N    128
#define FFT_HALF 64

static const float sin128[FFT_N] = {
     0.00000000f, 0.04906767f, 0.09801714f, 0.14673047f, 0.19509032f, 0.24298018f, 0.29028468f, 0.33688985f,
     0.38268343f, 0.42755509f, 0.47139674f, 0.51410274f, 0.55557023f, 0.59569930f, 0.63439328f, 0.67155895f,
     0.70710678f, 0.74095113f, 0.77301045f, 0.80320753f, 0.83146961f, 0.85772861f, 0.88192126f, 0.90398929f,
     0.92387953f, 0.94154407f, 0.95694034f, 0.97003125f, 0.98078528f, 0.98917651f, 0.99518473f, 0.99879546f,
     1.00000000f, 0.99879546f, 0.99518473f, 0.98917651f, 0.98078528f, 0.97003125f, 0.95694034f, 0.94154407f,
     0.92387953f, 0.90398929f, 0.88192126f, 0.85772861f, 0.83146961f, 0.80320753f, 0.77301045f, 0.74095113f,
     0.70710678f, 0.67155895f, 0.63439328f, 0.59569930f, 0.55557023f, 0.51410274f, 0.47139674f, 0.42755509f,
     0.38268343f, 0.33688985f, 0.29028468f, 0.24298018f, 0.19509032f, 0.14673047f, 0.09801714f, 0.04906767f,
     0.00000000f,-0.04906767f,-0.09801714f,-0.14673047f,-0.19509032f,-0.24298018f,-0.29028468f,-0.33688985f,
    -0.38268343f,-0.42755509f,-0.47139674f,-0.51410274f,-0.55557023f,-0.59569930f,-0.63439328f,-0.67155895f,
    -0.70710678f,-0.74095113f,-0.77301045f,-0.80320753f,-0.83146961f,-0.85772861f,-0.88192126f,-0.90398929f,
    -0.92387953f,-0.94154407f,-0.95694034f,-0.97003125f,-0.98078528f,-0.98917651f,-0.99518473f,-0.99879546f,
    -1.00000000f,-0.99879546f,-0.99518473f,-0.98917651f,-0.98078528f,-0.97003125f,-0.95694034f,-0.94154407f,
    -0.92387953f,-0.90398929f,-0.88192126f,-0.85772861f,-0.83146961f,-0.80320753f,-0.77301045f,-0.74095113f,
    -0.70710678f,-0.67155895f,-0.63439328f,-0.59569930f,-0.55557023f,-0.51410274f,-0.47139674f,-0.42755509f,
    -0.38268343f,-0.33688985f,-0.29028468f,-0.24298018f,-0.19509032f,-0.14673047f,-0.09801714f,-0.04906767f,
};

#define SIN128(k) sin128[(k) & 127]
#define COS128(k) sin128[((k) + 32) & 127]

/* --- FFT state --- */
static float fft_re[FFT_N];
static float fft_im[FFT_N];
static float fft_mag[FFT_HALF]; /* magnitude spectrum */
static float fft_peak_hz;
static uint8_t fft_valid;

/* --- Spectrogram --- */
#define SPEC_ROWS 108  /* (H - HEADER_H) / 2 = 109, round to 108 */
#define SPEC_BINS 32   /* first 32 FFT bins: 0–6.25 Hz */
static uint8_t spectrogram[SPEC_ROWS][SPEC_BINS];
static uint8_t spec_row;
static uint8_t spec_count; /* rows filled */

/* --- Update tracking --- */
static uint8_t last_ring_idx;
static uint8_t fft_counter;

/* --- Oscilloscope single-cycle trigger --- */
static uint32_t scope_min;
static uint32_t scope_max;
static uint8_t scope_locked;
static uint8_t scope_settle;
#define SCOPE_SETTLE_FRAMES 8

/* --- Helpers --- */

static float fast_sqrt(float x) {
    if (x <= 0.0f) return 0.0f;
    /* Quake-style + 1 Newton iteration */
    union { float f; uint32_t i; } u = {x};
    u.i = (u.i >> 1) + 0x1FC00000;
    u.f = 0.5f * (u.f + x / u.f);
    return u.f;
}

static uint8_t bitrev7(uint8_t x) {
    x = ((x & 0x55) << 1) | ((x >> 1) & 0x55);
    x = ((x & 0x33) << 2) | ((x >> 2) & 0x33);
    x = ((x & 0x0F) << 4) | ((x >> 4) & 0x0F);
    return x >> 1;
}

/* RGB565 heat map: black → blue → cyan → green → yellow → red → white */
static uint16_t heatmap(uint8_t v) {
    uint8_t r = 0, g = 0, b = 0;
    if (v < 43)       { b = v * 6; }
    else if (v < 85)  { b = 255; g = (v - 43) * 6; }
    else if (v < 128) { g = 255; b = 255 - (v - 85) * 6; }
    else if (v < 170) { g = 255; r = (v - 128) * 6; }
    else if (v < 213) { r = 255; g = 255 - (v - 170) * 6; }
    else              { r = 255; g = (v - 213) * 6; b = g; }
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
}

static void uint_to_str(uint32_t v, char *buf) {
    char tmp[8]; int i = 0;
    if (v == 0) { buf[0] = '0'; buf[1] = 0; return; }
    while (v > 0) { tmp[i++] = '0' + v % 10; v /= 10; }
    for (int j = 0; j < i; j++) buf[j] = tmp[i - 1 - j];
    buf[i] = 0;
}

/* Fixed-point frequency string "X.Xhz" */
static void freq_to_str(float hz, char *buf) {
    int whole = (int)hz;
    int frac = (int)((hz - whole) * 10.0f);
    if (frac < 0) frac = 0;
    char *p = buf;
    if (whole >= 10) *p++ = '0' + (whole / 10) % 10;
    *p++ = '0' + whole % 10;
    *p++ = '.';
    *p++ = '0' + frac;
    *p++ = 'H'; *p++ = 'z';
    *p = 0;
}

/* --- Header with title, right text, page dots --- */
static void draw_header(uint16_t *buf, uint16_t y, uint16_t h,
                         const char *title, const char *rtext) {
    font_draw_small(buf, W, 5, 3, y, h, title, 0xFFFF);
    if (rtext) {
        int rw = font_measure_small(rtext);
        font_draw_small(buf, W, W - rw - 5, 3, y, h, rtext, 0xBDF7);
    }
    /* Page indicator dots */
    int dx = (W - NUM_PAGES * 8) / 2;
    for (int p = 0; p < NUM_PAGES; p++) {
        uint16_t c = (p == page) ? 0xFFFF : 0x4208;
        for (int dy = 0; dy < 3; dy++) {
            int sy = 17 + dy - (int)y;
            if (sy < 0 || sy >= (int)h) continue;
            for (int ddx = 0; ddx < 3; ddx++)
                buf[sy * W + dx + p * 8 + ddx] = c;
        }
    }
}

/* ================================================================ */
/* FFT computation (128-point radix-2 DIT, float)                   */
/* ================================================================ */

static void compute_fft(void) {
    const uint32_t *ring = hr_ppg_ring();
    uint8_t idx = hr_ppg_ring_idx();

    /* Copy last 128 samples, compute mean */
    float mean = 0;
    for (int i = 0; i < FFT_N; i++) {
        fft_re[i] = (float)ring[(uint8_t)(idx - FFT_N + i)];
        mean += fft_re[i];
    }
    mean /= FFT_N;

    /* Hann window + DC removal */
    for (int i = 0; i < FFT_N; i++) {
        float w = 0.5f * (1.0f - COS128(i)); /* Hann: 0.5(1-cos(2πi/N)) */
        fft_re[i] = (fft_re[i] - mean) * w;
        fft_im[i] = 0.0f;
    }

    /* Bit-reverse permutation */
    for (int i = 0; i < FFT_N; i++) {
        int j = bitrev7(i);
        if (j > i) {
            float t;
            t = fft_re[i]; fft_re[i] = fft_re[j]; fft_re[j] = t;
            t = fft_im[i]; fft_im[i] = fft_im[j]; fft_im[j] = t;
        }
    }

    /* Butterfly stages */
    for (int s = 0; s < 7; s++) {
        int half = 1 << s;
        int step = half << 1;
        for (int k = 0; k < half; k++) {
            int tw = k * (FFT_N / step);
            float wr = COS128(tw);
            float wi = -SIN128(tw);
            for (int j = k; j < FFT_N; j += step) {
                float tr = wr * fft_re[j + half] - wi * fft_im[j + half];
                float ti = wr * fft_im[j + half] + wi * fft_re[j + half];
                fft_re[j + half] = fft_re[j] - tr;
                fft_im[j + half] = fft_im[j] - ti;
                fft_re[j] += tr;
                fft_im[j] += ti;
            }
        }
    }

    /* Magnitude + find peak (skip bin 0 = DC) */
    float max_mag = 0;
    int peak_bin = 1;
    for (int i = 0; i < FFT_HALF; i++) {
        fft_mag[i] = fast_sqrt(fft_re[i] * fft_re[i] + fft_im[i] * fft_im[i]);
        if (i >= 1 && fft_mag[i] > max_mag) {
            max_mag = fft_mag[i];
            peak_bin = i;
        }
    }
    fft_peak_hz = peak_bin * 25.0f / FFT_N; /* freq resolution = Fs/N */
    fft_valid = 1;
}

static void update_spectrogram(void) {
    if (!fft_valid) return;
    float max_mag = 0;
    for (int i = 0; i < SPEC_BINS; i++)
        if (fft_mag[i] > max_mag) max_mag = fft_mag[i];
    if (max_mag < 1.0f) max_mag = 1.0f;

    for (int i = 0; i < SPEC_BINS; i++) {
        int v = (int)(fft_mag[i] * 255.0f / max_mag);
        spectrogram[spec_row][i] = v > 255 ? 255 : v;
    }
    spec_row = (spec_row + 1) % SPEC_ROWS;
    if (spec_count < SPEC_ROWS) spec_count++;
}

/* Called from main loop at 25Hz — computes FFT every 5 new samples */
void hrview_update(void) {
    uint8_t idx = hr_ppg_ring_idx();
    uint8_t delta = idx - last_ring_idx; /* uint8_t wrapping */
    if (delta == 0) return;
    last_ring_idx = idx;
    fft_counter += delta;
    if (fft_counter >= 5) {
        fft_counter = 0;
        compute_fft();
        update_spectrogram();
    }
}

/* ================================================================ */
/* Page 0: PPG Oscilloscope                                         */
/* ================================================================ */

static void draw_oscilloscope(uint16_t *buf, uint16_t y, uint16_t h) {
    gradient_fill_v(buf, W, h, 0x0000, 0x0008, y, H);

    char bpm_str[8];
    uint8_t bpm = hr_get_bpm();
    if (bpm > 0) { uint_to_str(bpm, bpm_str); } else { bpm_str[0] = '-'; bpm_str[1] = '-'; bpm_str[2] = 0; }
    draw_header(buf, y, h, "PPG Live", bpm_str);

    const uint32_t *ring = hr_ppg_ring();
    uint8_t idx = hr_ppg_ring_idx();

    /* Determine period from FFT peak frequency */
    int period = 0;
    if (fft_valid && fft_peak_hz > 0.3f)
        period = (int)(25.0f / fft_peak_hz + 0.5f); /* samples per cycle */
    if (period < 6) period = 0;   /* too short = noise */
    if (period > 200) period = 0; /* too long = no signal */

    /* Samples to display and trigger start */
    int n_samples;
    int trig_start; /* ring index of first sample to draw */

    if (period > 0) {
        n_samples = period + period / 5; /* 1.2 cycles */

        /* Find trigger: rising zero-crossing, placed at screen center (x=120)
         * We need period*3/5 samples before trigger, period*3/5 after */
        uint32_t mean = 0;
        int mean_n = period * 2 < 256 ? period * 2 : 256;
        for (int i = 0; i < mean_n; i++)
            mean += ring[(uint8_t)(idx - 1 - i)];
        mean /= mean_n;

        int trig_at = -1; /* ring index of zero-crossing */
        for (int i = 2; i < 200; i++) {
            uint32_t cur  = ring[(uint8_t)(idx - i)];
            uint32_t prev = ring[(uint8_t)(idx - i - 1)];
            if (prev <= mean && cur > mean) {
                trig_at = (uint8_t)(idx - i);
                break;
            }
        }

        if (trig_at >= 0) {
            /* Place trigger at x=120 → half of samples before, half after */
            int pre = n_samples / 2;
            trig_start = (uint8_t)(trig_at - pre);
        } else {
            trig_start = (uint8_t)(idx - n_samples);
        }
    } else {
        n_samples = W; /* no lock — show raw 240 samples */
        trig_start = (uint8_t)(idx - W);
    }

    /* Min/max over visible samples for Y-scaling */
    uint32_t vmin = 0xFFFFFFFF, vmax = 0;
    for (int i = 0; i < n_samples; i++) {
        uint32_t v = ring[(uint8_t)(trig_start + i)];
        if (v > 0 && v < vmin) vmin = v;
        if (v > vmax) vmax = v;
    }
    if (vmax <= vmin) { vmin = 0; vmax = 1; }

    /* Amplitude lock */
    if (!scope_locked) {
        if (scope_settle == 0 || vmin < scope_min) scope_min = vmin;
        if (scope_settle == 0 || vmax > scope_max) scope_max = vmax;
        scope_settle++;
        if (scope_settle >= SCOPE_SETTLE_FRAMES) {
            uint32_t range = scope_max - scope_min;
            uint32_t margin = range / 6;
            scope_min = scope_min > margin ? scope_min - margin : 0;
            scope_max += margin;
            scope_locked = 1;
        }
    } else {
        if (vmin < scope_min) scope_min = vmin;
        if (vmax > scope_max) scope_max = vmax;
    }
    vmin = scope_min;
    vmax = scope_max;
    if (vmax <= vmin) { vmin = 0; vmax = 1; }

    int content_h = H - HEADER_H - 5;
    uint16_t color = 0x07E0;

    /* Draw waveform: n_samples stretched to 240px width */
    int prev_py = -1;
    for (int x = 0; x < W; x++) {
        /* Map screen x → sample index (linear interpolation) */
        int si = x * (n_samples - 1) / (W - 1);
        uint32_t v = ring[(uint8_t)(trig_start + si)];

        int py = HEADER_H + content_h - (int)((uint64_t)(v - vmin) * content_h / (vmax - vmin));
        if (py < HEADER_H) py = HEADER_H;
        if (py >= H - 5) py = H - 6;

        int sy = py - (int)y;
        if (sy >= 0 && sy < (int)h)
            buf[sy * W + x] = color;

        /* Vertical connect */
        if (prev_py >= 0) {
            int y0 = prev_py < py ? prev_py : py;
            int y1 = prev_py < py ? py : prev_py;
            for (int yy = y0; yy <= y1; yy++) {
                int syy = yy - (int)y;
                if (syy >= 0 && syy < (int)h)
                    buf[syy * W + x] = color;
            }
        }
        prev_py = py;
    }

    /* Status */
    if (hr_is_enabled()) {
        const char *status = period > 0 ? "LOCKED" : "MEASURING";
        uint16_t sc = period > 0 ? 0x07E0 : 0xF800;
        font_draw_small(buf, W, 5, H - 16, y, h, status, sc);
    }
}

/* ================================================================ */
/* Page 1: FFT Frequency Spectrum                                   */
/* ================================================================ */

static void draw_spectrum(uint16_t *buf, uint16_t y, uint16_t h) {
    gradient_fill_v(buf, W, h, 0x0008, 0x0000, y, H);

    char peak_str[12];
    if (fft_valid) freq_to_str(fft_peak_hz, peak_str);
    else { peak_str[0] = '-'; peak_str[1] = 0; }
    draw_header(buf, y, h, "Spectrum", peak_str);

    if (!fft_valid) {
        const char *msg = "Waiting for data...";
        int mw = font_measure_small(msg);
        font_draw_small(buf, W, (W - mw) / 2, 110, y, h, msg, 0x4208);
        return;
    }

    /* Find max magnitude for scaling (skip DC) */
    float max_m = 0;
    for (int i = 1; i < FFT_HALF; i++)
        if (fft_mag[i] > max_m) max_m = fft_mag[i];
    if (max_m < 1.0f) max_m = 1.0f;

    int bar_w = W / FFT_HALF; /* 3px per bar */
    int content_h = H - HEADER_H - 20;

    for (int i = 0; i < FFT_HALF; i++) {
        int bar_h = (int)(fft_mag[i] * content_h / max_m);
        if (bar_h < 0) bar_h = 0;
        if (bar_h > content_h) bar_h = content_h;

        int bx = i * bar_w + (W - FFT_HALF * bar_w) / 2;
        int by_top = HEADER_H + content_h - bar_h;
        int by_bot = HEADER_H + content_h;

        /* Color: frequency-based gradient (blue → red) */
        uint8_t cv = (i * 255) / FFT_HALF;
        uint16_t color = heatmap(cv);

        for (int bdy = by_top; bdy < by_bot; bdy++) {
            int sy = bdy - (int)y;
            if (sy < 0 || sy >= (int)h) continue;
            for (int bdx = 0; bdx < bar_w - 1; bdx++)
                buf[sy * W + bx + bdx] = color;
        }
    }

    /* X-axis labels */
    for (int hz = 0; hz <= 12; hz += 2) {
        char label[4];
        uint_to_str(hz, label);
        int lx = (hz * FFT_HALF * bar_w / 12) + (W - FFT_HALF * bar_w) / 2;
        font_draw_small(buf, W, lx, H - 16, y, h, label, 0x4208);
    }
}

/* ================================================================ */
/* Page 2: Spectrogram (Waterfall)                                  */
/* ================================================================ */

static void draw_spectrogram(uint16_t *buf, uint16_t y, uint16_t h) {
    /* No gradient — spectrogram fills the content area */
    for (int i = 0; i < (int)h * W; i++) buf[i] = 0;

    draw_header(buf, y, h, "Spectrogram", 0);

    if (spec_count == 0) {
        const char *msg = "Waiting for data...";
        int mw = font_measure_small(msg);
        font_draw_small(buf, W, (W - mw) / 2, 110, y, h, msg, 0x4208);
        return;
    }

    int content_h = H - HEADER_H;
    int row_h = content_h / SPEC_ROWS; /* pixels per spectrogram row */
    if (row_h < 1) row_h = 1;
    int bin_w = W / SPEC_BINS; /* pixels per frequency bin */

    for (int r = 0; r < (int)spec_count; r++) {
        /* Oldest row first (spec_row is next write position) */
        int ri = (spec_row - spec_count + r + SPEC_ROWS) % SPEC_ROWS;
        int py = HEADER_H + r * row_h;

        for (int b = 0; b < SPEC_BINS; b++) {
            uint16_t color = heatmap(spectrogram[ri][b]);
            int px = b * bin_w;
            for (int dy = 0; dy < row_h; dy++) {
                int sy = py + dy - (int)y;
                if (sy < 0 || sy >= (int)h) continue;
                for (int dx = 0; dx < bin_w; dx++)
                    buf[sy * W + px + dx] = color;
            }
        }
    }
}

/* ================================================================ */
/* Page 3: HR Timeline (last 4 hours)                               */
/* ================================================================ */

static void draw_timeline(uint16_t *buf, uint16_t y, uint16_t h) {
    gradient_fill_v(buf, W, h, 0x0000, 0x0008, y, H);

    char bpm_str[8];
    uint8_t bpm = hr_get_bpm();
    if (bpm > 0) uint_to_str(bpm, bpm_str);
    else { bpm_str[0] = '-'; bpm_str[1] = '-'; bpm_str[2] = 0; }
    draw_header(buf, y, h, "HR Timeline", bpm_str);

    uint8_t count = hr_bpm_hist_count();
    if (count < 2) {
        const char *msg = "Collecting data...";
        int mw = font_measure_small(msg);
        font_draw_small(buf, W, (W - mw) / 2, 110, y, h, msg, 0x4208);
        return;
    }

    const uint8_t *hist = hr_bpm_hist();
    uint8_t wi = hr_bpm_hist_write_idx();

    /* Y range: 40–180 BPM */
    int bpm_min = 40, bpm_max = 180;
    int content_h = H - HEADER_H - 20;
    int content_top = HEADER_H + 5;

    /* Grid lines at 60, 80, 100, 120, 140, 160 BPM */
    for (int g = 60; g <= 160; g += 20) {
        int gy = content_top + content_h - (g - bpm_min) * content_h / (bpm_max - bpm_min);
        int sy = gy - (int)y;
        if (sy >= 0 && sy < (int)h)
            for (int x = 0; x < W; x += 4) buf[sy * W + x] = 0x2104;
    }

    /* Plot BPM values as connected red line */
    int n = count > W ? W : count;
    int x_step = W;
    int prev_py = -1;

    for (int i = 0; i < n; i++) {
        int idx = (wi - n + i + 240) % 240;
        int val = hist[idx];
        if (val < bpm_min) val = bpm_min;
        if (val > bpm_max) val = bpm_max;

        int px = i * (W - 1) / (n - 1);
        int py = content_top + content_h - (val - bpm_min) * content_h / (bpm_max - bpm_min);

        /* Draw point */
        for (int dy = -1; dy <= 1; dy++) {
            int sy = py + dy - (int)y;
            if (sy >= 0 && sy < (int)h)
                buf[sy * W + px] = 0xF800;
        }

        /* Connect to previous */
        if (prev_py >= 0 && i > 0) {
            int ppx = (i - 1) * (W - 1) / (n - 1);
            int y0 = prev_py < py ? prev_py : py;
            int y1 = prev_py < py ? py : prev_py;
            int mx = (ppx + px) / 2;
            for (int yy = y0; yy <= y1; yy++) {
                int sy = yy - (int)y;
                if (sy >= 0 && sy < (int)h)
                    buf[sy * W + mx] = 0xF800;
            }
        }
        prev_py = py;
    }

    /* Y-axis labels */
    font_draw_small(buf, W, 2, content_top - 2, y, h, "180", 0x4208);
    font_draw_small(buf, W, 2, content_top + content_h - 2, y, h, "40", 0x4208);
    (void)x_step;
}

/* ================================================================ */
/* Page 4: HRV Analysis                                             */
/* ================================================================ */

static void draw_hrv(uint16_t *buf, uint16_t y, uint16_t h) {
    gradient_fill_v(buf, W, h, 0x0008, 0x0000, y, H);

    uint8_t rr_n = hr_rr_count();
    const uint16_t *rr = hr_rr_buf();
    uint8_t rr_wi = hr_rr_write_idx();

    /* Compute RMSSD */
    float rmssd = 0;
    if (rr_n >= 2) {
        float sum_sq = 0;
        for (int i = 1; i < rr_n; i++) {
            int idx_c = (rr_wi - rr_n + i) & 63;
            int idx_p = (rr_wi - rr_n + i - 1) & 63;
            float diff = (float)((int)rr[idx_c] - (int)rr[idx_p]) * 40.0f; /* ms at 25Hz */
            sum_sq += diff * diff;
        }
        rmssd = fast_sqrt(sum_sq / (rr_n - 1));
    }

    char rmssd_str[12];
    if (rr_n >= 2) {
        uint_to_str((uint32_t)rmssd, rmssd_str);
        int l = 0; while (rmssd_str[l]) l++;
        rmssd_str[l] = 'm'; rmssd_str[l+1] = 's'; rmssd_str[l+2] = 0;
    } else { rmssd_str[0] = '-'; rmssd_str[1] = 0; }

    draw_header(buf, y, h, "HRV Analysis", rmssd_str);

    if (rr_n < 4) {
        const char *msg = "Need more beats...";
        int mw = font_measure_small(msg);
        font_draw_small(buf, W, (W - mw) / 2, 110, y, h, msg, 0x4208);
        return;
    }

    /* Stress indicator */
    const char *stress;
    uint16_t stress_color;
    if (rmssd > 50.0f)      { stress = "Relaxed"; stress_color = 0x07E0; }
    else if (rmssd > 20.0f) { stress = "Normal";  stress_color = 0xFFE0; }
    else                    { stress = "Stressed"; stress_color = 0xF800; }
    int sw = font_measure_small(stress);
    font_draw_small(buf, W, (W - sw) / 2, 30, y, h, stress, stress_color);

    /* Poincaré plot: RR_n vs RR_{n+1} */
    /* Find min/max RR for scaling */
    uint16_t rr_min = 0xFFFF, rr_max = 0;
    for (int i = 0; i < rr_n; i++) {
        uint16_t v = rr[(rr_wi - rr_n + i) & 63];
        if (v < rr_min) rr_min = v;
        if (v > rr_max) rr_max = v;
    }
    if (rr_max <= rr_min) { rr_min = 0; rr_max = 1; }

    /* Add 10% margin */
    uint16_t range = rr_max - rr_min;
    if (range < 4) range = 4;
    rr_min = rr_min > range/4 ? rr_min - range/4 : 0;
    rr_max += range/4;

    int plot_x0 = 30, plot_y0 = 50;
    int plot_w = W - 60, plot_h = H - 70;

    /* Plot border */
    for (int x = plot_x0; x < plot_x0 + plot_w; x++) {
        int sy1 = plot_y0 - (int)y;
        int sy2 = plot_y0 + plot_h - (int)y;
        if (sy1 >= 0 && sy1 < (int)h) buf[sy1 * W + x] = 0x2104;
        if (sy2 >= 0 && sy2 < (int)h) buf[sy2 * W + x] = 0x2104;
    }
    for (int yy = plot_y0; yy < plot_y0 + plot_h; yy++) {
        int sy = yy - (int)y;
        if (sy < 0 || sy >= (int)h) continue;
        buf[sy * W + plot_x0] = 0x2104;
        buf[sy * W + plot_x0 + plot_w - 1] = 0x2104;
    }

    /* Identity line (RR_n = RR_{n+1}) */
    for (int i = 0; i < plot_w && i < plot_h; i++) {
        int px = plot_x0 + i;
        int py = plot_y0 + plot_h - 1 - i * plot_h / plot_w;
        int sy = py - (int)y;
        if (sy >= 0 && sy < (int)h) buf[sy * W + px] = 0x2104;
    }

    /* Scatter points */
    for (int i = 1; i < rr_n; i++) {
        uint16_t rr_n_val = rr[(rr_wi - rr_n + i - 1) & 63];
        uint16_t rr_n1_val = rr[(rr_wi - rr_n + i) & 63];

        int px = plot_x0 + (int)((uint32_t)(rr_n_val - rr_min) * (plot_w - 1) / (rr_max - rr_min));
        int py = plot_y0 + plot_h - 1 - (int)((uint32_t)(rr_n1_val - rr_min) * (plot_h - 1) / (rr_max - rr_min));

        /* 3×3 cyan dot */
        for (int dy = -1; dy <= 1; dy++) {
            int sy = py + dy - (int)y;
            if (sy < 0 || sy >= (int)h) continue;
            for (int dx = -1; dx <= 1; dx++) {
                int sx = px + dx;
                if (sx >= plot_x0 && sx < plot_x0 + plot_w)
                    buf[sy * W + sx] = 0x07FF;
            }
        }
    }

    /* Axis labels */
    font_draw_small(buf, W, plot_x0 + plot_w / 2 - 15, H - 14, y, h, "RR(n)", 0x4208);
    font_draw_small(buf, W, 0, plot_y0 + plot_h / 2 - 6, y, h, "n+1", 0x4208);
}

/* ================================================================ */
/* Public API                                                       */
/* ================================================================ */

void hrview_init(void) {
    page = 0;
    scope_locked = 0;
    scope_settle = 0;
    scope_min = 0;
    scope_max = 0;
    hr_set_continuous(1);
}
void hrview_exit(void) { hr_set_continuous(0); }

void hrview_draw(uint16_t *buf, uint16_t y, uint16_t h) {
    switch (page) {
    case 0: draw_oscilloscope(buf, y, h); break;
    case 1: draw_spectrum(buf, y, h); break;
    case 2: draw_spectrogram(buf, y, h); break;
    case 3: draw_timeline(buf, y, h); break;
    case 4: draw_hrv(buf, y, h); break;
    }
}

void hrview_handle_gesture(uint8_t gesture) {
    if (gesture == 4) /* SWIPE_RIGHT */
        page = (page + 1) % NUM_PAGES;
    else if (gesture == 3) /* SWIPE_LEFT */
        page = (page + NUM_PAGES - 1) % NUM_PAGES;
}
