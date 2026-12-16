// [AI-GENERATED: Claude Code]
/**
 * @file main.c
 * @brief Firmware entry point with a compile-time mode switch.
 *
 * APP_MODE (set below, or -DAPP_MODE=n in MPLAB X: Project Properties > xc16-gcc > Preprocessing):
 *   0: RUN. Gesture library: classify each window and show its icon on the matrix.
 *   1: RECORD. Same as RUN plus the raw C2 stream (HELLO every 2 s, one WINDOW frame per gesture) on UART1 / HC-06
 *      Bluetooth for tools/recorder.py (tools/RECORDING.md). Same as main_record.c, plus the icon.
 *   2: FRAME VIEW. Shows what the gesture pipeline sees (CONTRACTS C8: gravity-aligned {forward, left, up} accel):
 *        red dot  = horizontal push (forward / left), pointing the way you push, whatever direction you face;
 *        border   = vertical push: green = up, blue = down.
 *      UART1: header "FRAME f,l,u(512/g)", then "f,l,u" per sample (100 Hz) and "TAP" on a double tap
 *      (double tap = re-calibrate the gyro). Use it to check a gesture's shape before recording.
 *   3: LED TEST. No sensor. Loops: whole matrix red, green, blue, white (1 s each), then one white pixel walking
 *      row by row from (0,0) to (7,7) (100 ms each). A pixel that stays dark or shows the wrong colour is bad; if
 *      nothing lights, the first pixel or the data line is bad (all data passes through pixel 1 first).
 *
 * Modes 0-2: hold the wand still for ~1 s after power-on (gyro calibration). The dim white centre shows it.
 * If no MPU6050 answers: 2 blinks (board_error_blink codes in board.h); mode 2 also prints "NO MPU6050 WHO=0xNN"
 * (00 = nothing on the bus, 70/72/98 = a clone chip).
 *
 * HC06_SET_115200 = 1: at boot, send "AT+BAUD8" at 9600 baud to switch a factory HC-06 to 115200, then run the
 * selected mode. Flash it ONCE with the HC-06 NOT connected over Bluetooth (LED blinking), then set it back to 0.
 * UART_TEST_9600 = 1 (diagnostic): run UART1 at 9600 instead of 115200 after boot. If text then appears, the HC-06
 * is still at its factory 9600 baud and needs the HC06_SET_115200 step above.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "board.h"
#include "p24_regs.h"
#include "ws2812_pic24.h"
#include "display.h"

#ifndef APP_MODE
#define APP_MODE 1
#endif

#if (APP_MODE == 0) || (APP_MODE == 1)
#include "gesture.h"
#include "icons.h"
#elif APP_MODE == 2
#include "board_axes.h"
#include "gesture_port.h"
#include "mpu6050.h"
#include "tap.h"
#include "imu_fusion.h"
#include "frame.h"
#elif APP_MODE == 3
/* LED TEST: display and ws2812 only */
#else
#error "APP_MODE must be 0 (RUN), 1 (RECORD), 2 (FRAME VIEW) or 3 (LED TEST)"
#endif

#ifndef HC06_SET_115200
#define HC06_SET_115200 0
#endif
/** 1 = run UART1 at 9600 instead of 115200 (diagnostic: text appears only if the HC-06 is still at 9600). */
#ifndef UART_TEST_9600
#define UART_TEST_9600 0
#endif

/** Milliseconds after start-up during which the "hold still" centre is shown (gyro calibration takes ~0.85 s). */
#define CAL_SHOW_MS 1000U
/** RUN / RECORD: re-send the matrix picture this often (ms). */
#define REFRESH_MS 200U
/** RUN / RECORD: blank the matrix this long (ms) after a gesture icon appears (battery). */
#define ICON_HOLD_MS 2000U
/** RUN / RECORD: how often (ms) the icon's tilt angle is re-checked. */
#define TILT_MS 20U
/** RUN / RECORD idle marble: redraw period (ms). */
#define MARBLE_MS 40U
/** Marble travel: 1/16 pixel per gravity count x MARBLE_GAIN / 32 (7/32: ~30 degrees of tilt reaches the edge). */
#define MARBLE_GAIN 7
/** In-plane gravity (|x| + |y|, 512 = 1 g): below TILT_FLAT (~16 deg) the matrix counts as flat and the icon snaps
 * back to its normal orientation; above TILT_MIN (~25 deg) it points uphill; in between the angle holds. */
#define TILT_FLAT 140
#define TILT_MIN 220

/** WS2812 wire bytes for one frame (display_render output). */
static uint8_t s_wire[DISPLAY_BYTES];

/**
 * Render the framebuffer and send it to the matrix.
 * @return true if the frame was sent, false if too soon after the previous frame
 */
static bool show_frame(void)
{
    (void)display_render(s_wire);
    return ws2812_show(s_wire, DISPLAY_BYTES);
}

#if APP_MODE != 3
/**
 * Add a colour to one pixel, saturating each channel at 255 (display_render then scales by DISPLAY_CAP / 255).
 * @param row 0..7
 * @param col 0..7
 * @param r   red to add, 0..255
 * @param g   green to add
 * @param b   blue to add
 */
static void px_add(uint8_t row, uint8_t col, uint16_t r, uint16_t g, uint16_t b)
{
    uint8_t cur[3] = {0U, 0U, 0U};
    display_get(row, col, cur);
    r = (uint16_t)(r + cur[0]);
    g = (uint16_t)(g + cur[1]);
    b = (uint16_t)(b + cur[2]);
    display_set(row, col, (uint8_t)((r > 255U) ? 255U : r), (uint8_t)((g > 255U) ? 255U : g),
                (uint8_t)((b > 255U) ? 255U : b));
}

/** Draw the "hold still" sign: dim white 2x2 centre on a cleared matrix. */
static void draw_hold_still(void)
{
    display_clear();
    px_add(3U, 3U, 64U, 64U, 64U);
    px_add(3U, 4U, 64U, 64U, 64U);
    px_add(4U, 3U, 64U, 64U, 64U);
    px_add(4U, 4U, 64U, 64U, 64U);
}
#endif

#if (APP_MODE == 0) || (APP_MODE == 1)
/** sin and cos of k * 22.5 degrees, k = 0..15, scaled by 128 (exact 128 at the quarter turns, so 0/90/180/270
 * degree icons come out pixel-exact). */
static const int16_t k_sin16[16] = {0, 49, 91, 118, 128, 118, 91, 49, 0, -49, -91, -118, -128, -118, -91, -49};
static const int16_t k_cos16[16] = {128, 118, 91, 49, 0, -49, -91, -118, -128, -118, -91, -49, 0, 49, 91, 118};

/**
 * Pick the icon angle (16 steps of 22.5 degrees, clockwise) that points the icon's top at "up" (gravity projected
 * onto the matrix), i.e. uphill when the face-up matrix is tilted. Pitch and roll turn it; yaw cannot (gravity carries
 * no heading). Held about flat (gravity almost out of the matrix plane) the icon returns to angle 0, with a band
 * between TILT_FLAT and TILT_MIN where the angle holds, plus a small hysteresis between steps against flicker.
 *
 * Screen axes (display.c framebuffer, row 0 = top): wand +X points down the rows and wand +Y along the columns
 * (the FRAME VIEW mapping, main.c mode 2), so "up" on the screen is x = +gy (right), y = -gx (up).
 * @param g   gravity, wand frame, 512 = 1 g, up at rest (gesture_gravity)
 * @param cur current angle index 0..15
 * @return new angle index 0..15
 */
static uint8_t tilt_angle(const int16_t g[3], uint8_t cur)
{
    int32_t x = (int32_t)g[1];
    int32_t y = -(int32_t)g[0];
    int32_t mag = ((x < 0) ? -x : x) + ((y < 0) ? -y : y);
    int32_t best_s;
    int32_t cur_s;
    uint8_t best = 0U;
    uint8_t k;
    if (mag < TILT_FLAT) {
        return 0U;
    }
    if (mag < TILT_MIN) {
        return cur;
    }
    best_s = -2147483647L;
    for (k = 0U; k < 16U; k++) {
        /* projection of (x, y) on the direction k * 22.5 degrees clockwise from up: x sin + y cos */
        int32_t sc = x * k_sin16[k] + y * k_cos16[k];
        if (sc > best_s) {
            best_s = sc;
            best = k;
        }
    }
    cur_s = x * k_sin16[cur] + y * k_cos16[cur];
    /* hysteresis: switch only when the best direction beats the current one by 4 x (|x| + |y|), i.e. once the tilt
     * is a few degrees past the half-way line between two steps (scores are about 128 x the tilt) */
    if ((best != cur) && ((best_s - cur_s) * 32 > mag * 128)) {
        return best;
    }
    return cur;
}

/**
 * Draw an icon turned k * 22.5 degrees clockwise about the matrix centre. Each pixel samples the 8x8 bitmap
 * bilinearly at the un-turned position, so diagonals come out thinner and softer instead of jagged; pixels with
 * under 1/4 coverage stay dark. Arrows use hand-drawn 8-direction bitmaps and the circles a fixed ring
 * (icon_draw_circle), so neither is smeared. TWIST and THRUST are always drawn upright.
 * @param id gesture id as icon_bitmap()
 * @param k  angle index 0..15
 */
static void draw_icon_turned(int8_t id, uint8_t k)
{
    int8_t adir = icon_arrow_dir(id);
    if ((id == (int8_t)GESTURE_TWIST) || (id == (int8_t)GESTURE_THRUST)) {
        k = 0U;                        /* symmetric icons: never turned (2026-12-16) */
    }
    if ((id == (int8_t)GESTURE_CIRCLE_CW) || (id == (int8_t)GESTURE_CIRCLE_CCW)) {
        icon_draw_circle(id, k);       /* ring stays put; only the head, fade and gap travel round it */
        return;
    }
    if (adir >= 0) {
        /* arrows: hand-drawn thin arrow in the nearest of 8 directions (45-degree steps), no smearing */
        uint8_t c[3];
        icon_color(id, c);
        display_clear();
        display_draw_bitmap(icon_arrow8((uint8_t)((uint8_t)adir + (uint8_t)((k + 1U) >> 1))), c[0], c[1], c[2]);
        return;
    }
    const uint8_t *bits = icon_bitmap(id);
    uint8_t rgb[3];
    uint8_t r;
    uint8_t c;
    icon_color(id, rgb);
    display_clear();
    for (r = 0U; r < 8U; r++) {
        for (c = 0U; c < 8U; c++) {
            /* destination centre offset, pixels x 256 (x right, y up) */
            int32_t x = ((int32_t)(2 * (int16_t)c) - 7) * 128;
            int32_t y = (7 - (int32_t)(2 * (int16_t)r)) * 128;
            /* turn back counter-clockwise by the angle: source = R_ccw * destination */
            int32_t xs = (x * k_cos16[k] - y * k_sin16[k]) / 128;
            int32_t ys = (x * k_sin16[k] + y * k_cos16[k]) / 128;
            /* source column/row, pixels x 256, offset by +8 pixels so the shifts below see no negative value */
            int32_t sc = xs + 896 + 2048;           /* 896 = 3.5 px */
            int32_t sr = 896 - ys + 2048;
            int16_t c0 = (int16_t)(sc >> 8) - 8;
            int16_t r0 = (int16_t)(sr >> 8) - 8;
            int32_t fc = sc & 255;
            int32_t fr = sr & 255;
            int32_t cov = 0;                         /* coverage: lit at >= 1/4, brightness scales with it */
            uint8_t i;
            for (i = 0U; i < 4U; i++) {
                int16_t rr = (int16_t)(r0 + (int16_t)(i >> 1));
                int16_t cc = (int16_t)(c0 + (int16_t)(i & 1U));
                int32_t w = (((i & 1U) != 0U) ? fc : (256 - fc)) * (((i >> 1) != 0U) ? fr : (256 - fr));
                if ((rr >= 0) && (rr < 8) && (cc >= 0) && (cc < 8) &&
                    (((bits[rr] >> (7 - cc)) & 1U) != 0U)) {
                    cov += w;
                }
            }
            cov >>= 8;                               /* 0..256 */
            if (cov >= 64) {
                display_set(r, c, (uint8_t)(((int32_t)rgb[0] * cov) >> 8), (uint8_t)(((int32_t)rgb[1] * cov) >> 8),
                            (uint8_t)(((int32_t)rgb[2] * cov) >> 8));
            }
        }
    }
}

/** Idle marble state: position in 1/16 pixel (16 x column / row of the pixel centre, 0..112). */
static int16_t s_mx = 56;
static int16_t s_my = 56;

/**
 * Idle "marble": a soft dot that rolls downhill as the board tilts (pitch and roll from gravity) and whose colour
 * says how level the board is: green flat, yellow at about 60 degrees, red on edge or upside down. Eases toward its
 * target each call so it glides instead of jumping. Yaw is not shown (no heading reference, it would drift).
 *
 * Screen mapping as tilt_angle(): wand +X runs down the rows and +Y along the columns, so downhill (against "up")
 * is row += -gx, col += -gy.
 * @param g gravity, wand frame, 512 = 1 g, up at rest (gesture_gravity)
 */
static void marble_draw(const int16_t g[3])
{
    int32_t tx = 56 - (((int32_t)g[1] * MARBLE_GAIN) / 32);   /* column target, 1/16 px */
    int32_t ty = 56 - (((int32_t)g[0] * MARBLE_GAIN) / 32);   /* row target */
    int32_t z = g[2];
    uint16_t red;
    uint16_t grn;
    uint8_t x0;
    uint8_t y0;
    uint16_t fx;
    uint16_t fy;
    uint8_t i;
    tx = (tx < 0) ? 0 : ((tx > 112) ? 112 : tx);
    ty = (ty < 0) ? 0 : ((ty > 112) ? 112 : ty);
    s_mx = (int16_t)(s_mx + (int16_t)((tx - s_mx) / 3));       /* ease: a third of the way per frame */
    s_my = (int16_t)(s_my + (int16_t)((ty - s_my) / 3));
    /* colour from the vertical component: z = 512 flat (green), 256 ~60 deg (yellow), <= 0 on edge/upside down */
    z = (z < 0) ? 0 : ((z > 512) ? 512 : z);
    red = (uint16_t)(((512 - z) * 255) / 256);
    grn = (uint16_t)((z * 255) / 256);
    red = (red > 255U) ? 255U : red;                           /* full colour: a centred marble is split over 4 px */
    grn = (grn > 255U) ? 255U : grn;
    display_clear();
    x0 = (uint8_t)(s_mx / 16);
    y0 = (uint8_t)(s_my / 16);
    fx = (uint16_t)(s_mx % 16);
    fy = (uint16_t)(s_my % 16);
    for (i = 0U; i < 4U; i++) {
        uint8_t dc = (uint8_t)(i & 1U);
        uint8_t dr = (uint8_t)(i >> 1);
        uint16_t w = (uint16_t)((dc ? fx : (uint16_t)(16U - fx)) * (dr ? fy : (uint16_t)(16U - fy)));  /* 0..256 */
        if ((w != 0U) && ((x0 + dc) < 8U) && ((y0 + dr) < 8U)) {
            px_add((uint8_t)(y0 + dr), (uint8_t)(x0 + dc), (uint16_t)((red * w) / 256U), (uint16_t)((grn * w) / 256U),
                   0U);
        }
    }
}

/**
 * RUN and RECORD: start the library (100 Hz, +-4 g: must match the model), show "hold still" until the gyro is calibrated, then
 * show the icon of every classified window. Blinks 2 (no sensor) or 3 (config differs from the model) on failure.
 * Each icon stays ICON_HOLD_MS; otherwise the idle marble shows (marble_draw), or "hold still" until the gyro is
 * calibrated. While shown an icon turns with the board's pitch and roll so its top
 * points up (tilt_angle, 16 steps), re-checked every TILT_MS. The matrix is re-sent every REFRESH_MS, so a frame corrupted on the wire (marginal LED supply) heals itself.
 * @param stream true = RECORD (raw C2 stream on; the icon is skipped rather than block the stream)
 */
static void run_gestures(bool stream)
{
    uint16_t t0 = 0U;
    uint16_t refresh_ms;
    uint16_t tilt_ms;
    uint16_t marble_ms;
    bool icon_on = false;                  /* true while a gesture icon is on the matrix (marble hidden) */
    int8_t icon_id = GESTURE_NONE;         /* icon currently shown */
    uint8_t ang = 0U;                      /* icon angle index 0..15 */
    int16_t grav[3];
    int8_t rc = gesture_init(100U, 4U);
    if (rc == -2) {
        board_error_blink(2);
    } else if (rc != 0) {
        board_error_blink(3);
    }
    if (stream) {
        gesture_stream_raw(true);          /* HELLO every 2 s + one C2 frame per captured window */
    }
    draw_hold_still();
    while (!show_frame()) {
        /* wait for the WS2812 gap (<= 2 ms) */
    }
    refresh_ms = board_millis();
    tilt_ms = refresh_ms;
    marble_ms = refresh_ms;
    for (;;) {
        if (gesture_poll()) {
            int8_t id = gesture_classify(NULL);   /* in RECORD this also queues the window's frame */
            if (id != GESTURE_NONE) {             /* NONE: keep the marble */
                if (gesture_gravity(grav)) {
                    ang = tilt_angle(grav, ang);
                }
                draw_icon_turned(id, ang);
                icon_id = id;
                icon_on = true;
                if (stream) {
                    (void)show_frame();
                } else {
                    while (!show_frame()) {
                        /* wait for the WS2812 gap */
                    }
                }
                t0 = board_millis();
            }
        }
        if (icon_on && ((uint16_t)(board_millis() - t0) >= ICON_HOLD_MS)) {
            icon_on = false;               /* hold time over: the marble takes the screen back */
        }
        if ((uint16_t)(board_millis() - tilt_ms) >= TILT_MS) {
            tilt_ms = board_millis();
            if (icon_on && gesture_gravity(grav)) {
                uint8_t a = tilt_angle(grav, ang);
                if (a != ang) {
                    ang = a;
                    draw_icon_turned(icon_id, ang);
                    (void)show_frame();    /* if the WS2812 gap is not over, REFRESH_MS sends it */
                }
            }
        }
        if (!icon_on && ((uint16_t)(board_millis() - marble_ms) >= MARBLE_MS)) {
            marble_ms = board_millis();
            if (gesture_gravity(grav)) {
                marble_draw(grav);
            } else {
                draw_hold_still();         /* gyro still calibrating: hold the wand still */
            }
            (void)show_frame();
        }
        if ((uint16_t)(board_millis() - refresh_ms) >= REFRESH_MS) {
            if (show_frame()) {            /* same picture again: repairs a glitched frame within REFRESH_MS */
                refresh_ms = board_millis();
            }
        }
    }
}
#endif

#if APP_MODE == 2
/*
 * Screen orientation of the red dot (bench-tuned 2026-12-02 by Hadi for the MPU6050 + matrix mounting):
 * LED_SWAP_XY = 1 swaps the axes (forward -> rows, left -> columns), then LED_FLIP_X / LED_FLIP_Y mirror the screen
 * columns / rows. Held flat, {forward, left} equals wand {X, Y}, so the old tilt-test settings still apply.
 */
#ifndef LED_SWAP_XY
#define LED_SWAP_XY 1
#endif
#ifndef LED_FLIP_X
#define LED_FLIP_X 1
#endif
#ifndef LED_FLIP_Y
#define LED_FLIP_Y 1
#endif
/** A push is shown from this size up (40 counts ~ 0.08 g). */
#define VIEW_MIN 40

/** Sensor-to-wand axis table (BENCH C-8). */
static const board_axes_t s_axes = BOARD_AXES;
/** Software double-tap detector. */
static tap_t s_tap;
/** Set by on_imu on a double tap; read and cleared by sensor_service. */
static bool s_tapped;
/** board_millis() of the latest sample (sensor watchdog). */
static uint16_t s_sample_ms;
/** Fusion and frame state (the same modules the gesture library uses). */
static imu_t s_imu;
static frame_t s_frm;
/** Latest {forward, left, up} sample; valid once s_ready. */
static int16_t s_out[3];
/** false while the gyro calibrates (after start-up and after each double tap). */
static bool s_ready;

/** Restart fusion and frame: re-measure the gyro bias (hold still ~0.85 s). */
static void view_restart(void)
{
    imu_init(&s_imu);
    frame_init(&s_frm);
    s_ready = false;
}

/**
 * Clamp a 1/16-pixel coordinate to the inner 6x6 (pixel centres 1..6 = 16..96), so the 2x2 spot stays on the matrix.
 * @param v coordinate in 1/16 px
 * @return v limited to 16..96
 */
static int32_t inner_clamp(int32_t v)
{
    if (v < 16) {
        return 16;
    }
    if (v > 96) {
        return 96;
    }
    return v;
}

/**
 * Draw one anti-aliased red dot: (vx, vy) counts go to centre 3.5 px + v / 256 x 2.5 px (0.5 g reaches the inner
 * edge) through LED_SWAP_XY / LED_FLIP_X / LED_FLIP_Y, spread over the 2x2 pixels around it (weights sum to 256).
 * @param vx forward value (counts)
 * @param vy left value (counts)
 */
static void dot_draw(int16_t vx, int16_t vy)
{
    int32_t cx;
    int32_t cy;
    uint8_t x0;
    uint8_t y0;
    uint16_t fx;
    uint16_t fy;
    uint8_t i;

#if LED_SWAP_XY
    cx = 56 + ((int32_t)vy * 40) / 256;
    cy = 56 + ((int32_t)vx * 40) / 256;
#else
    cx = 56 + ((int32_t)vx * 40) / 256;
    cy = 56 + ((int32_t)vy * 40) / 256;
#endif
#if LED_FLIP_X
    cx = 112 - cx;
#endif
#if LED_FLIP_Y
    cy = 112 - cy;
#endif
    cx = inner_clamp(cx);
    cy = inner_clamp(cy);
    x0 = (uint8_t)(cx / 16);
    y0 = (uint8_t)(cy / 16);
    fx = (uint16_t)(cx % 16);
    fy = (uint16_t)(cy % 16);
    for (i = 0U; i < 4U; i++) {
        uint8_t dc = (uint8_t)(i & 1U);
        uint8_t dr = (uint8_t)(i >> 1);
        uint16_t w = (uint16_t)((dc ? fx : (uint16_t)(16U - fx)) * (dr ? fy : (uint16_t)(16U - fy)));  /* 0..256 */
        if (w != 0U) {
            px_add((uint8_t)(y0 + dr), (uint8_t)(x0 + dc), (uint16_t)((255U * w) / 256U), 0U, 0U);
        }
    }
}

/**
 * Draw the frame view: "hold still" while calibrating, else the red horizontal-push dot and the vertical border.
 * @param flash true = dim white background (re-calibration confirmation after a double tap)
 */
static void view_draw(bool flash)
{
    int16_t up;
    uint8_t k;
    if (!s_ready) {
        draw_hold_still();
        return;
    }
    display_clear();
    if (flash) {
        for (k = 0U; k < 64U; k++) {
            px_add((uint8_t)(k / 8U), (uint8_t)(k % 8U), 32U, 32U, 32U);
        }
    }
    if ((s_out[0] >= VIEW_MIN) || (s_out[0] <= -VIEW_MIN) || (s_out[1] >= VIEW_MIN) || (s_out[1] <= -VIEW_MIN)) {
        dot_draw((int16_t)-s_out[0], (int16_t)-s_out[1]);   /* negated: the dot points the way the wand is pushed */
    }
    up = (int16_t)(s_out[2] - 512);                         /* 512 = 1 g at rest */
    if ((up >= VIEW_MIN) || (up <= -VIEW_MIN)) {
        for (k = 0U; k < 28U; k++) {                         /* border: rows 0 and 7, columns 0 and 7 */
            uint8_t row = (k < 8U) ? 0U : ((k < 16U) ? 7U : (uint8_t)(1U + ((k - 16U) % 6U)));
            uint8_t col = (k < 16U) ? (uint8_t)(k % 8U) : ((k < 22U) ? 0U : 7U);
            px_add(row, col, 0U, (up > 0) ? 255U : 0U, (up > 0) ? 0U : 255U);
        }
    }
}

/**
 * Write a signed decimal number into buf (no printf on the target, C7).
 * @param v   value to format
 * @param buf at least 6 bytes
 * @return number of bytes written
 */
static uint8_t fmt_i16(int16_t v, uint8_t *buf)
{
    uint8_t tmp[5];
    uint8_t n = 0U;
    uint8_t k = 0U;
    uint16_t u;

    if (v < 0) {
        buf[n++] = (uint8_t)'-';
        u = (uint16_t)(-(int32_t)v);
    } else {
        u = (uint16_t)v;
    }
    do {
        tmp[k++] = (uint8_t)('0' + (u % 10U));
        u /= 10U;
    } while (u != 0U);
    while (k != 0U) {
        buf[n++] = tmp[--k];
    }
    return n;
}

/**
 * mpu6050_drain_imu callback: tap detector on the raw accel, fusion + frame, and "f,l,u\r\n" on UART1 if room.
 * @param a   accel, wand frame, 512 counts/g
 * @param g   gyro, wand frame, 32.8 counts per deg/s
 * @param ctx unused
 */
static void on_imu(const int16_t a[3], const int16_t g[3], void *ctx)
{
    imu_out_t io;
    uint8_t line[22];                  /* 3 x "-2048" + 2 commas + CR LF = 19 */
    uint8_t n = 0U;
    uint8_t k;

    (void)ctx;
    s_sample_ms = board_millis();
    if (tap_feed(&s_tap, a)) {
        s_tapped = true;
    }
    if (!imu_feed(&s_imu, a, g, &io)) {
        return;
    }
    frame_feed(&s_frm, &s_imu, &io, a, g, s_out);
    s_ready = true;
    for (k = 0U; k < 3U; k++) {
        n = (uint8_t)(n + fmt_i16(s_out[k], &line[n]));
        line[n++] = (k < 2U) ? (uint8_t)',' : (uint8_t)'\r';
    }
    line[n++] = (uint8_t)'\n';
    if (port_tx_room() >= n) {
        port_tx_write(line, n);
    }
}

/**
 * Drain every 10 ms (or at once on the INT0 FIFO-overflow flag). Watchdog: no sample for 300 ms means the MPU6050
 * probably reset (it powers up asleep), so re-initialise it, restart the calibration and print "REINIT" /
 * "REINIT FAIL".
 * @return true if a double tap was seen on this call
 */
static bool sensor_service(void)
{
    static uint16_t last_ms;
    bool more = true;
    bool tap;
    uint16_t now = board_millis();

    if (!port_take_fifo_flag() && (uint16_t)(now - last_ms) < 10U) {
        return false;
    }
    last_ms = now;
    while (more) {
        if (mpu6050_drain_imu(on_imu, NULL, NULL, &more) < 0) {
            more = false;
        }
    }
    tap = s_tapped;
    s_tapped = false;
    if ((uint16_t)(board_millis() - s_sample_ms) >= 300U) {
        static const uint8_t ok_msg[8] = {'R', 'E', 'I', 'N', 'I', 'T', '\r', '\n'};
        static const uint8_t fail_msg[13] = {'R', 'E', 'I', 'N', 'I', 'T', ' ', 'F', 'A', 'I', 'L', '\r', '\n'};
        bool ok = (mpu6050_init_imu(&s_axes) == MPU6050_OK);
        s_sample_ms = board_millis();
        if (ok) {
            view_restart();
        }
        if (ok && port_tx_room() >= 8U) {
            port_tx_write(ok_msg, 8U);
        } else if (!ok && port_tx_room() >= 13U) {
            port_tx_write(fail_msg, 13U);
        }
    }
    return tap;
}

/**
 * Start the sensor with the gyroscopes on. If no MPU6050 answers, queue "NO MPU6050 WHO=0xNN\r\n" and blink 2.
 */
static void sensor_start(void)
{
    static const char hex[] = "0123456789ABCDEF";
    uint8_t msg[22] = {'N', 'O', ' ', 'M', 'P', 'U', '6', '0', '5', '0', ' ', 'W', 'H', 'O', '=', '0', 'x',
                       '0', '0', '\r', '\n', 0U};
    tap_init(&s_tap);
    s_tapped = false;
    view_restart();
    if (mpu6050_init_imu(&s_axes) != MPU6050_OK) {
        uint8_t who = mpu6050_who_am_i();
        msg[17] = (uint8_t)hex[(uint8_t)(who >> 4)];
        msg[18] = (uint8_t)hex[(uint8_t)(who & 0x0FU)];
        if (port_tx_room() >= 21U) {
            port_tx_write(msg, 21U);
        }
        board_error_blink(2);
    }
    s_sample_ms = board_millis();
}

/** FRAME VIEW main loop: drain, draw at ~25 fps, double tap = re-calibrate (300 ms white flash). */
static void run_view(void)
{
    static const uint8_t hdr[] = "FRAME f,l,u(512/g)\r\n";
    static const uint8_t tap_msg[5] = {'T', 'A', 'P', '\r', '\n'};
    uint16_t frame_ms;
    uint16_t tap_ms = 0U;
    bool tap_on = false;

    sensor_start();
    frame_ms = board_millis();
    if (port_tx_room() >= (uint8_t)(sizeof(hdr) - 1U)) {
        port_tx_write(hdr, (uint8_t)(sizeof(hdr) - 1U));
    }
    for (;;) {
        if (sensor_service()) {
            if (port_tx_room() >= 5U) {
                port_tx_write(tap_msg, 5U);
            }
            view_restart();
            tap_on = true;
            tap_ms = board_millis();
        }
        if (tap_on && (uint16_t)(board_millis() - tap_ms) >= 300U) {
            tap_on = false;
        }
        if ((uint16_t)(board_millis() - frame_ms) >= 40U) {   /* ~25 fps */
            view_draw(tap_on);
            if (show_frame()) {
                frame_ms = board_millis();
            }
        }
    }
}
#endif /* APP_MODE == 2 */

#if APP_MODE == 3
/** LED TEST: time per solid colour (ms). */
#define LEDTEST_SOLID_MS 1000U
/** LED TEST: time per pixel of the walk (ms). */
#define LEDTEST_WALK_MS 100U

/**
 * Fill the whole framebuffer with one colour.
 * @param r red 0..255
 * @param g green 0..255
 * @param b blue 0..255
 */
static void fill_all(uint8_t r, uint8_t g, uint8_t b)
{
    uint8_t row;
    uint8_t col;
    for (row = 0U; row < 8U; row++) {
        for (col = 0U; col < 8U; col++) {
            display_set(row, col, r, g, b);
        }
    }
}

/**
 * LED TEST loop: solid red, green, blue, white, then a walking white pixel; repeats forever. The picture is
 * re-sent every REFRESH_MS so a glitched frame heals. Never returns.
 */
static void run_led_test(void)
{
    static const uint8_t solid[4][3] = {{255U, 0U, 0U}, {0U, 255U, 0U}, {0U, 0U, 255U}, {255U, 255U, 255U}};
    uint8_t step = 0U;                 /* 0..3 = solid colours, 4..67 = walk pixel (step - 4) */
    uint16_t t_step = board_millis();
    uint16_t t_show = t_step;
    bool dirty = true;

    for (;;) {
        uint16_t now = board_millis();
        uint16_t dur = (step < 4U) ? LEDTEST_SOLID_MS : LEDTEST_WALK_MS;
        if ((uint16_t)(now - t_step) >= dur) {
            t_step = now;
            step = (uint8_t)((step >= 67U) ? 0U : (step + 1U));
            dirty = true;
        }
        if (dirty) {
            if (step < 4U) {
                fill_all(solid[step][0], solid[step][1], solid[step][2]);
            } else {
                uint8_t i = (uint8_t)(step - 4U);
                display_clear();
                display_set((uint8_t)(i >> 3), (uint8_t)(i & 7U), 255U, 255U, 255U);
            }
        }
        if (dirty || ((uint16_t)(now - t_show) >= REFRESH_MS)) {
            if (show_frame()) {
                t_show = now;
                dirty = false;
            }
        }
    }
}
#endif /* APP_MODE == 3 */

#if HC06_SET_115200
/**
 * Blocking wait on the 1 ms tick (application code only, never library code).
 * @param ms milliseconds to wait
 */
static void wait_ms(uint16_t ms)
{
    uint16_t t0 = board_millis();
    while ((uint16_t)(board_millis() - t0) < ms) {
        /* wait */
    }
}

/**
 * Send one string on UART1 by polling (the TX ring/ISR is not used yet at this point).
 * @param str NUL-terminated text
 */
static void uart1_puts_polled(const char *str)
{
    while (*str != '\0') {
        while (U1STAbits.UTXBF) {
            /* UTXBF = 1: transmit buffer full */
        }
        U1TXREG = (uint8_t)*str++;     /* U1TXREG: next byte to transmit */
    }
    while (!U1STAbits.TRMT) {
        /* TRMT = 0: shift register still sending */
    }
}

/**
 * Switch a factory HC-06 (9600 baud) to 115200: "AT+BAUD8" at 9600, then UART1 back to 115200.
 * Works only while the HC-06 is not connected over Bluetooth. Sent twice: old (linvor) firmware wants no line
 * ending, newer clones want CR LF; the extra copy is ignored by either. Matrix pixel 0 is blue while busy.
 */
static void hc06_set_115200(void)
{
    display_clear();
    display_set(0U, 0U, 0U, 0U, 255U);
    while (!show_frame()) {
        /* wait for the WS2812 gap */
    }
    wait_ms(1000U);                    /* HC-06 boot time */
    U1BRG = 416;                       /* U1BRG = 416: 16e6 / (4 * 417) = 9592 baud (-0.08 %), HC-06 factory rate */
    uart1_puts_polled("AT+BAUD8");
    wait_ms(1500U);                    /* linvor firmware ends a command after ~1 s of silence */
    uart1_puts_polled("AT+BAUD8\r\n");
    wait_ms(1500U);
    U1BRG = 34;                        /* U1BRG = 34: back to 114286 baud (C6.1) */
    U1STAbits.OERR = 0;                /* OERR = 0: clear the RX overrun caused by the unread "OK115200" reply */
}
#endif

/**
 * Firmware entry point; runs the loop selected by APP_MODE.
 * @return never returns
 */
int main(void)
{
    board_init();
    ws2812_init();
    display_clear();
    while (!show_frame()) {
        /* first frame: blank the matrix (power-up colours are random) */
    }
#if HC06_SET_115200
    hc06_set_115200();
#endif
#if UART_TEST_9600
    U1BRG = 416;                       /* U1BRG = 416: 16e6 / (4 * 417) = 9592 baud, HC-06 factory rate (diagnostic) */
#endif

#if APP_MODE == 0
    run_gestures(false);
#elif APP_MODE == 1
    run_gestures(true);
#elif APP_MODE == 2
    run_view();
#else
    run_led_test();
#endif
    for (;;) {
        /* not reached: every mode loops forever */
    }
}
// [END AI-GENERATED]
