// [AI-GENERATED: Claude Code]
/**
 * @file imu_fusion.h
 * @brief Integer complementary filter (ticket IMU-1, docs/agent/hadi/briefs/MODE5_spec.md 2); feeds the gesture frame (C8).
 *
 * Feeds 100 Hz accel (512 counts/g) + gyro (32.8 counts per deg/s) samples in wand frame and returns:
 *  - grav: a gravity estimate rotated by the gyro and slowly pulled toward the accelerometer, so shaking the board
 *    does not move it ("which way is down");
 *  - lin:  acceleration with that gravity removed (about 0 at rest, follows pushes);
 *  - heading: turn about the vertical since the last (re)start (no magnetometer, so it drifts slowly).
 * The gyro bias is measured at each (re)start: hold the board still for ~0.85 s.
 * No float, no malloc, no blocking; C99 `/` only, no shifts of negative values.
 */
#ifndef IMU_FUSION_H
#define IMU_FUSION_H

#include <stdint.h>
#include <stdbool.h>

#define IMU_CAL_SKIP  20     /**< samples ignored after (re)start: gyro settling, hand leaving the board */
#define IMU_CAL_N     64     /**< samples averaged for the gyro bias (hold still) */
#define IMU_ALPHA_DIV 64     /**< accel correction weight 1/64 per sample (time constant ~0.64 s at 100 Hz) */
#define IMU_G_CLAMP   65535  /**< gravity estimate clamp per axis, Q6 counts (2 g) */
#define IMU_D_CLAMP   8192   /**< per-sample angle clamp per axis, Q15 rad */
#define IMU_TURN      205887 /**< one turn (2*pi) in Q15 rad */

/** Filter state. Treat as opaque; set up with imu_init. */
typedef struct {
    int32_t g[3];        /**< gravity estimate, accel counts x 64 (Q6): 1 g = 32768 */
    int32_t bias_sum[3]; /**< gyro sum during calibration */
    int16_t bias[3];     /**< gyro bias, raw counts */
    int32_t heading;     /**< rotation about the gravity axis, Q15 rad, in [0, IMU_TURN) */
    uint8_t cal_n;       /**< samples seen since (re)start; IMU_CAL_SKIP + IMU_CAL_N = ready */
} imu_t;

/** Filter output for one sample. */
typedef struct {
    int16_t  grav[3];    /**< gravity estimate, accel counts (512 = 1 g) */
    int16_t  lin[3];     /**< accel minus gravity, accel counts, within +/-4095 */
    uint16_t heading;    /**< turn about the vertical, one turn = 0..65535 */
} imu_out_t;

/**
 * (Re)start the filter: zeros every field, so the next IMU_CAL_SKIP + IMU_CAL_N samples calibrate the gyro bias.
 * @param m filter state (must not be NULL)
 */
void imu_init(imu_t *m);

/**
 * Feed one sample (MODE5_spec.md section 2, steps 1-6).
 * @param m   filter state (must not be NULL)
 * @param a   accel in wand frame, counts (512/g), each in [-2048, 2047]
 * @param w   raw gyro in wand frame, counts (32.8 per deg/s)
 * @param out receives the outputs when the function returns true; untouched when it returns false
 * @return false while calibrating (the first IMU_CAL_SKIP + IMU_CAL_N samples after imu_init), else true
 */
bool imu_feed(imu_t *m, const int16_t a[3], const int16_t w[3], imu_out_t *out);

#endif /* IMU_FUSION_H */
// [END AI-GENERATED]
