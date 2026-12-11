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
 *
 * Every mode: hold the wand still for ~1 s after power-on (gyro calibration). The dim white centre shows it.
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
#else
#error "APP_MODE must be 0 (RUN), 1 (RECORD) or 2 (FRAME VIEW)"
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

#if (APP_MODE == 0) || (APP_MODE == 1)
/**
 * RUN and RECORD: start the library (100 Hz, +-4 g: must match the model), show "hold still" for CAL_SHOW_MS, then
 * show the icon of every classified window. Blinks 2 (no sensor) or 3 (config differs from the model) on failure.
 * Each icon is blanked ICON_HOLD_MS after it appears. The matrix is re-sent every REFRESH_MS, so a frame corrupted on the wire (marginal LED supply) heals itself.
 * @param stream true = RECORD (raw C2 stream on; the icon is skipped rather than block the stream)
 */
static void run_gestures(bool stream)
{
    uint16_t t0;
    uint16_t refresh_ms;
    uint16_t hold_ms = CAL_SHOW_MS;        /* how long the current picture stays before it is blanked */
    bool cal_shown = true;                 /* true while a picture (hold-still or icon) waits to be blanked */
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
    t0 = board_millis();
    refresh_ms = t0;
    for (;;) {
        if (gesture_poll()) {
            int8_t id = gesture_classify(NULL);   /* in RECORD this also queues the window's frame */
            display_clear();
            icon_show(id);
            if (stream) {
                (void)show_frame();
            } else {
                while (!show_frame()) {
                    /* wait for the WS2812 gap */
                }
            }
            cal_shown = (id != GESTURE_NONE);   /* blank NONE needs no timer */
            hold_ms = ICON_HOLD_MS;
            t0 = board_millis();
        }
        if (cal_shown && ((uint16_t)(board_millis() - t0) >= hold_ms)) {
            display_clear();               /* hold time over: blank the matrix */
            if (show_frame()) {
                cal_shown = false;
            }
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
#else
    run_view();
#endif
    for (;;) {
        /* not reached: every mode loops forever */
    }
}
// [END AI-GENERATED]
