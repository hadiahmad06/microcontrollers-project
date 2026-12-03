// [AI-GENERATED: Claude Code]
/* Independent stand-in implementation of MODE5_spec.md section 2 (harness proof only; written from the spec). */
#include "imu_fusion.h"

/** Clamp x to [-l, l]. @param x value @param l limit @return clamped. */
static int32_t lim(int32_t x, int32_t l)
{
    return x > l ? l : (x < -l ? -l : x);
}

/** Restart. @param m state @return None. */
void imu_init(imu_t *m)
{
    int i;
    for (i = 0; i < 3; i++) {
        m->g[i] = 0; m->bias_sum[i] = 0; m->bias[i] = 0;
    }
    m->heading = 0;
    m->cal_n = 0;
}

/** One sample. @param m state @param a accel @param w gyro @param out outputs @return true if out written. */
bool imu_feed(imu_t *m, const int16_t a[3], const int16_t w[3], imu_out_t *out)
{
    int32_t d[3], og[3], dot;
    int i;
    if (m->cal_n < IMU_CAL_SKIP) {
        m->cal_n = (uint8_t)(m->cal_n + 1);
        return false;
    }
    if (m->cal_n < IMU_CAL_SKIP + IMU_CAL_N) {
        for (i = 0; i < 3; i++) {
            m->bias_sum[i] = m->bias_sum[i] + w[i];
        }
        m->cal_n = (uint8_t)(m->cal_n + 1);
        if (m->cal_n == IMU_CAL_SKIP + IMU_CAL_N) {
            for (i = 0; i < 3; i++) {
                m->bias[i] = (int16_t)(m->bias_sum[i] / IMU_CAL_N);
                m->g[i] = lim(a[i] * 64, IMU_G_CLAMP);
            }
            m->heading = 0;
        }
        return false;
    }
    for (i = 0; i < 3; i++) {
        int32_t wc = w[i] - m->bias[i];
        d[i] = lim(wc * 1429 / 8192, IMU_D_CLAMP);
        og[i] = m->g[i];
    }
    m->g[0] += (og[1] * d[2] - og[2] * d[1]) / 32768;
    m->g[1] += (og[2] * d[0] - og[0] * d[2]) / 32768;
    m->g[2] += (og[0] * d[1] - og[1] * d[0]) / 32768;
    for (i = 0; i < 3; i++) {
        m->g[i] += (a[i] * 64 - m->g[i]) / IMU_ALPHA_DIV;
        m->g[i] = lim(m->g[i], IMU_G_CLAMP);
    }
    dot = d[0] * m->g[0] + d[1] * m->g[1] + d[2] * m->g[2];
    m->heading += dot / 32768;
    if (m->heading < 0) {
        m->heading += IMU_TURN;
    }
    if (m->heading >= IMU_TURN) {
        m->heading -= IMU_TURN;
    }
    for (i = 0; i < 3; i++) {
        out->grav[i] = (int16_t)(m->g[i] / 64);
        out->lin[i] = (int16_t)(a[i] - m->g[i] / 64);
    }
    out->heading = (uint16_t)(((uint32_t)m->heading * 20860u) >> 16);
    return true;
}
// [END AI-GENERATED]
