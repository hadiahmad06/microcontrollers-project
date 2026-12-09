// [AI-GENERATED: Claude Code]
/**
 * @file frame.c
 * @brief Gravity-aligned, heading-free gesture frame (CONTRACTS C8). See frame.h. Python twin: tools/frame_ref.py.
 *
 * Method (our own, no borrowed code): F is a world-fixed vector seen from the rotating wand, so it is turned by the
 * gyro exactly like imu_fusion turns gravity (v += v x d). While the wand is still, F is pulled toward the tip
 * direction projected on the ground; every sample F is made perpendicular to U again (Gram-Schmidt) and rescaled.
 * Bounds (all int32_t): Q14 components stay below 2^15 after normalisation; every product of two is < 5.4e8 and every
 * sum of three is < 2^31; squared lengths are summed in uint32_t (< 3.3e9).
 */
#include "frame.h"
#include "features.h"   /* features_isqrt32 */

/** Clamp v to [lo, hi]. @param v value @param lo low limit @param hi high limit @return clamped value */
static int32_t clamp_range(int32_t v, int32_t lo, int32_t hi)
{
    if (v > hi) { return hi; }
    if (v < lo) { return lo; }
    return v;
}

/** Absolute value of an int32_t that is never INT32_MIN here. @param v value @return |v| */
static int32_t abs32(int32_t v)
{
    return (v < 0) ? -v : v;
}

/**
 * Scale v to length FRAME_ONE (Q14) if its length is at least min_len.
 * @param v       vector, |v[k]| < 2^15 + 2^15
 * @param min_len minimum length to accept
 * @return true if v was rescaled, false (v unchanged) if it was shorter than min_len
 */
static bool unitize(int32_t v[3], int32_t min_len)
{
    uint32_t n2 = (uint32_t)(v[0] * v[0]) + (uint32_t)(v[1] * v[1]) + (uint32_t)(v[2] * v[2]);
    int32_t n = (int32_t)features_isqrt32(n2);
    uint8_t k;
    if (n < min_len) {
        return false;
    }
    for (k = 0u; k < 3u; k++) {
        v[k] = (v[k] * FRAME_ONE) / n;
    }
    return true;
}

/**
 * The tip (wand X) projected on the plane perpendicular to u: p = X - (X.u) u, then unit length.
 * @param u unit up vector, Q14
 * @param t receives the unit tip direction (only valid when true is returned)
 * @return true if the projection is at least FRAME_MIN_PROJ long (tip not near vertical)
 */
static bool tip_target(const int32_t u[3], int32_t t[3])
{
    t[0] = FRAME_ONE - (u[0] * u[0]) / FRAME_ONE;
    t[1] = -((u[0] * u[1]) / FRAME_ONE);
    t[2] = -((u[0] * u[2]) / FRAME_ONE);
    return unitize(t, FRAME_MIN_PROJ);
}

/**
 * Set F from scratch: the tip direction, or, with the tip near vertical, (wand Y projected) x U.
 * @param fr frame state
 * @param u  unit up vector, Q14
 * @return None.
 */
static void set_from_tip(frame_t *fr, const int32_t u[3])
{
    int32_t q[3];
    if (tip_target(u, fr->f)) {
        return;
    }
    q[0] = -((u[1] * u[0]) / FRAME_ONE);
    q[1] = FRAME_ONE - (u[1] * u[1]) / FRAME_ONE;
    q[2] = -((u[1] * u[2]) / FRAME_ONE);
    fr->f[0] = (q[1] * u[2] - q[2] * u[1]) / FRAME_ONE;   /* F = L x U */
    fr->f[1] = (q[2] * u[0] - q[0] * u[2]) / FRAME_ONE;
    fr->f[2] = (q[0] * u[1] - q[1] * u[0]) / FRAME_ONE;
    if (!unitize(fr->f, 1)) {
        fr->f[0] = FRAME_ONE;
        fr->f[1] = 0;
        fr->f[2] = 0;
    }
}

void frame_init(frame_t *fr)
{
    fr->f[0] = FRAME_ONE;
    fr->f[1] = 0;
    fr->f[2] = 0;
    fr->ready = false;
}

void frame_feed(frame_t *fr, const imu_t *m, const imu_out_t *io, const int16_t a[3], const int16_t w[3],
                int16_t out[3])
{
    int32_t u[3];
    int32_t d[3];
    int32_t c[3];
    int32_t t[3];
    int32_t l[3];
    int32_t dt;
    bool still = true;
    bool valid;
    uint8_t k;

    /* 1. U = unit gravity (grav is +1 g up at rest, |grav[k]| <= 1023); fall back to wand Z if it is tiny. */
    for (k = 0u; k < 3u; k++) {
        u[k] = (int32_t)io->grav[k];
    }
    if (!unitize(u, 128)) {
        u[0] = 0;
        u[1] = 0;
        u[2] = FRAME_ONE;
    }

    /* 2. Gyro angle per sample (imu_fusion step 2) and stillness test. */
    for (k = 0u; k < 3u; k++) {
        int32_t wc = (int32_t)w[k] - (int32_t)m->bias[k];
        d[k] = clamp_range((wc * 1429) / 8192, -IMU_D_CLAMP, IMU_D_CLAMP);
        if ((abs32(wc) >= FRAME_STILL_W) || (abs32((int32_t)io->lin[k]) >= FRAME_STILL_A)) {
            still = false;
        }
    }

    if (!fr->ready) {
        set_from_tip(fr, u);
        fr->ready = true;
    } else {
        /* 3. Turn F with the wand (F is fixed in the room): F += F x d. */
        c[0] = (fr->f[1] * d[2] - fr->f[2] * d[1]) / 32768;
        c[1] = (fr->f[2] * d[0] - fr->f[0] * d[2]) / 32768;
        c[2] = (fr->f[0] * d[1] - fr->f[1] * d[0]) / 32768;
        for (k = 0u; k < 3u; k++) {
            fr->f[k] += c[k];
        }
        /* 4. While still, pull F toward where the tip points (re-aims the frame between gestures). */
        valid = tip_target(u, t);
        if (still && valid) {
            for (k = 0u; k < 3u; k++) {
                fr->f[k] += (t[k] - fr->f[k]) / FRAME_PULL_DIV;
            }
        }
    }

    /* 5. Keep F horizontal and unit: F -= (F.u) u, rescale; if it collapsed, set it again from the tip. */
    dt = (fr->f[0] * u[0] + fr->f[1] * u[1] + fr->f[2] * u[2]) / FRAME_ONE;
    for (k = 0u; k < 3u; k++) {
        fr->f[k] -= (dt * u[k]) / FRAME_ONE;
    }
    if (!unitize(fr->f, 1024)) {
        set_from_tip(fr, u);
    }

    /* 6. L = U x F, then project the sample: {a.F, a.L, a.U}, clamped to the C1.1 range. */
    l[0] = (u[1] * fr->f[2] - u[2] * fr->f[1]) / FRAME_ONE;
    l[1] = (u[2] * fr->f[0] - u[0] * fr->f[2]) / FRAME_ONE;
    l[2] = (u[0] * fr->f[1] - u[1] * fr->f[0]) / FRAME_ONE;
    out[0] = (int16_t)clamp_range(((int32_t)a[0] * fr->f[0] + (int32_t)a[1] * fr->f[1] + (int32_t)a[2] * fr->f[2])
                                  / FRAME_ONE, -2048, 2047);
    out[1] = (int16_t)clamp_range(((int32_t)a[0] * l[0] + (int32_t)a[1] * l[1] + (int32_t)a[2] * l[2])
                                  / FRAME_ONE, -2048, 2047);
    out[2] = (int16_t)clamp_range(((int32_t)a[0] * u[0] + (int32_t)a[1] * u[1] + (int32_t)a[2] * u[2])
                                  / FRAME_ONE, -2048, 2047);
}
// [END AI-GENERATED]
