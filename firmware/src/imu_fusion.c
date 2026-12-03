// [AI-GENERATED: Claude Code]
/**
 * @file imu_fusion.c
 * @brief Integer complementary filter (ticket IMU-1). Spec: docs/agent/hadi/briefs/MODE5_spec.md section 2.
 *
 * Method: the standard complementary filter idea (integrate the gyro for short-term attitude, pull slowly toward the
 * accelerometer for long-term gravity), written here from the spec in Q-format integers. No code was borrowed.
 * Bounds: |g| <= 65535 and |d| <= 8192, so each product <= 5.37e8 and each sum of two or three products
 * <= 1.61e9 < 2^31 (all arithmetic in int32_t).
 */
#include "imu_fusion.h"

/** Clamp v to [-lim, lim]. @param v value @param lim positive limit @return clamped value */
static int32_t clamp32(int32_t v, int32_t lim)
{
    if (v > lim) { return lim; }
    if (v < -lim) { return -lim; }
    return v;
}

void imu_init(imu_t *m)
{
    uint8_t k;
    for (k = 0u; k < 3u; k++) {
        m->g[k] = 0;
        m->bias_sum[k] = 0;
        m->bias[k] = 0;
    }
    m->heading = 0;
    m->cal_n = 0u;
}

bool imu_feed(imu_t *m, const int16_t a[3], const int16_t w[3], imu_out_t *out)
{
    int32_t d[3];
    int32_t c[3];
    int32_t p;
    uint8_t k;

    /* Step 1: calibration. Skip IMU_CAL_SKIP samples, then average IMU_CAL_N gyro samples for the bias. */
    if (m->cal_n < (uint8_t)IMU_CAL_SKIP) {
        m->cal_n++;
        return false;
    }
    if (m->cal_n < (uint8_t)(IMU_CAL_SKIP + IMU_CAL_N)) {
        for (k = 0u; k < 3u; k++) {
            m->bias_sum[k] += (int32_t)w[k];
        }
        m->cal_n++;
        if (m->cal_n == (uint8_t)(IMU_CAL_SKIP + IMU_CAL_N)) {
            for (k = 0u; k < 3u; k++) {
                m->bias[k] = (int16_t)(m->bias_sum[k] / IMU_CAL_N);
                m->g[k] = clamp32((int32_t)a[k] * 64, IMU_G_CLAMP);  /* a may read up to 4 g */
            }
            m->heading = 0;
        }
        return false;
    }

    /* Step 2: rate to angle per sample, Q15 rad: 1 count = 1/32.8 deg/s; x 0.01 s x pi/180 x 32768 = 0.17436;
     * 1429/8192 = 0.17444. |wc| <= 65535, so wc * 1429 < 9.4e7. */
    for (k = 0u; k < 3u; k++) {
        int32_t wc = (int32_t)w[k] - (int32_t)m->bias[k];
        d[k] = clamp32((wc * 1429) / 8192, IMU_D_CLAMP);
    }

    /* Step 3: a world-fixed vector seen from the rotating body changes by g x (omega dt). Old g on the right. */
    c[0] = m->g[1] * d[2] - m->g[2] * d[1];
    c[1] = m->g[2] * d[0] - m->g[0] * d[2];
    c[2] = m->g[0] * d[1] - m->g[1] * d[0];
    for (k = 0u; k < 3u; k++) {
        m->g[k] += c[k] / 32768;
    }

    /* Step 4: pull 1/64 of the way toward the accelerometer, then clamp to 2 g. */
    for (k = 0u; k < 3u; k++) {
        m->g[k] += ((int32_t)a[k] * 64 - m->g[k]) / IMU_ALPHA_DIV;
        m->g[k] = clamp32(m->g[k], IMU_G_CLAMP);
    }

    /* Step 5: heading = rotation about the gravity axis: (d . g) / |g|, with |g| ~ 32768 (1 g). */
    p = (d[0] * m->g[0] + d[1] * m->g[1] + d[2] * m->g[2]) / 32768;
    m->heading += p;
    if (m->heading < 0) {
        m->heading += IMU_TURN;
    }
    if (m->heading >= IMU_TURN) {
        m->heading -= IMU_TURN;
    }

    /* Step 6: outputs. |g / 64| <= 1023 and |a| <= 2048, so lin fits in +/-4095. heading * 20860 < 2^32. */
    for (k = 0u; k < 3u; k++) {
        out->grav[k] = (int16_t)(m->g[k] / 64);
        out->lin[k] = (int16_t)((int32_t)a[k] - m->g[k] / 64);
    }
    out->heading = (uint16_t)(((uint32_t)m->heading * 20860u) >> 16);
    return true;
}
// [END AI-GENERATED]
