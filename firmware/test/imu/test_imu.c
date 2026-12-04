// [AI-GENERATED: Claude Code]
/*
 * test_imu.c - driver for the integer complementary filter imu_fusion (ticket IMU-1T).
 *
 * Written from the SPEC (docs/agent/hadi/briefs/MODE5_spec.md section 2), not from imu_fusion.c.
 * Two parts:
 *   1. generated op sequences (vectors.h, from gen_vectors.py + imu_ref.py): after every imu_init / imu_feed the
 *      return value, every output field (only when true; when false the output struct must be untouched) and
 *      every imu_t field (g, bias_sum, bias, heading, cal_n) are compared with the Python model;
 *   2. physical sanity checks with tolerances: static 1 g, constant z-rate heading, rotation about x / y with a
 *      consistent accelerometer, and an accelerometer step (gyro-stabilised gravity moves only by alpha).
 * Prints one line per group and "imu tests: all groups passed (N checks)"; exits 0 on success, 1 on failure.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include "imu_fusion.h"
#include "vectors.h"

static int32_t g_checks;
static int32_t g_fails;

/** Count one check; on failure count it and print the message (first 25 failures only). */
#define CHECK(cond, ...) do { g_checks++; if (!(cond)) { g_fails++; if (g_fails <= 25) { printf(__VA_ARGS__); printf("\n"); } } } while (0)

/**
 * Compare the exposed state of the filter with the expected record.
 *
 * @param m   filter state under test.
 * @param v   expected record.
 * @param idx global op index (for messages).
 * @param grp group name (for messages).
 * @return None.
 */
static void check_state(const imu_t *m, const imu_vec_t *v, uint32_t idx, const char *grp)
{
    uint8_t k;
    for (k = 0u; k < 3u; k++) {
        CHECK(m->g[k] == v->g[k], "%s op %lu: g[%u] got %ld want %ld", grp, (unsigned long)idx, (unsigned)k, (long)m->g[k], (long)v->g[k]);
        CHECK(m->bias_sum[k] == v->bsum[k], "%s op %lu: bias_sum[%u] got %ld want %ld", grp, (unsigned long)idx, (unsigned)k, (long)m->bias_sum[k], (long)v->bsum[k]);
        CHECK(m->bias[k] == v->bias[k], "%s op %lu: bias[%u] got %d want %d", grp, (unsigned long)idx, (unsigned)k, (int)m->bias[k], (int)v->bias[k]);
    }
    CHECK(m->heading == v->head, "%s op %lu: heading got %ld want %ld", grp, (unsigned long)idx, (long)m->heading, (long)v->head);
    CHECK(m->cal_n == v->cal, "%s op %lu: cal_n got %u want %u", grp, (unsigned long)idx, (unsigned)m->cal_n, (unsigned)v->cal);
}

/**
 * Run one group of generated ops against the real filter.
 *
 * @param m     filter state (persists across the ops of the group).
 * @param start index of the first op.
 * @param count number of ops.
 * @param name  group name.
 * @return None.
 */
static void run_group(imu_t *m, uint32_t start, uint32_t count, const char *name)
{
    uint32_t i;
    for (i = start; i < start + count; i++) {
        const imu_vec_t *v = &VEC[i];
        if (v->kind == 1) {
            imu_out_t out;
            imu_out_t orig;
            bool ret;
            uint8_t k;
            /* sentinel pattern: "untouched while calibrating" is observable */
            memset(&out, 0x5A, sizeof out);
            orig = out;
            ret = imu_feed(m, v->a, v->w, &out);
            CHECK((int)ret == (int)v->ret, "%s op %lu: ret got %d want %d", name, (unsigned long)i, (int)ret, (int)v->ret);
            if (v->ret) {
                for (k = 0u; k < 3u; k++) {
                    CHECK(out.grav[k] == v->grav[k], "%s op %lu: grav[%u] got %d want %d", name, (unsigned long)i, (unsigned)k, (int)out.grav[k], (int)v->grav[k]);
                    CHECK(out.lin[k] == v->lin[k], "%s op %lu: lin[%u] got %d want %d", name, (unsigned long)i, (unsigned)k, (int)out.lin[k], (int)v->lin[k]);
                }
                CHECK(out.heading == v->hd, "%s op %lu: heading_u16 got %u want %u", name, (unsigned long)i, (unsigned)out.heading, (unsigned)v->hd);
            } else {
                CHECK(memcmp(&out, &orig, sizeof out) == 0, "%s op %lu: out modified while calibrating", name, (unsigned long)i);
            }
        } else {
            /* kind 0: sequence start, state is garbage beforehand (init must zero every field);
             * kind 2: mid-stream restart with live state */
            if (v->kind == 0) {
                memset(m, 0xA5, sizeof *m);
            }
            imu_init(m);
        }
        check_state(m, v, i, name);
    }
}

/**
 * Circular distance between two heading_u16 values (one turn = 65536).
 *
 * @param a first value.
 * @param b second value.
 * @return distance in [0, 32768].
 */
static int32_t hd_dist(int32_t a, int32_t b)
{
    int32_t d = (a - b) % 65536;
    if (d < 0) {
        d += 65536;
    }
    return d > 32768 ? 65536 - d : d;
}

/**
 * Feed the 84 calibration samples with fixed accel and gyro.
 *
 * @param m filter state (already imu_init'ed).
 * @param a accel triple.
 * @param w gyro triple.
 * @return None.
 */
static void calibrate(imu_t *m, const int16_t a[3], const int16_t w[3])
{
    imu_out_t out;
    int32_t i;
    for (i = 0; i < VEC_NCAL; i++) {
        bool r = imu_feed(m, a, w, &out);
        CHECK(!r, "calibrate: sample %ld returned true", (long)i);
    }
}

/**
 * Physical check 1: constant 1 g on z, gyro equal to its bias (zero rate), 400 samples with +-4 count accel noise.
 * Expect grav stays (0,0,512) +-4 (the noise is zero-mean and low-passed 1/64), lin = a - grav within +-8,
 * heading stays 0.
 *
 * @return None.
 */
static void phys_static(void)
{
    imu_t m;
    imu_out_t out;
    const int16_t bias[3] = {37, -52, 11};
    int32_t i;
    uint8_t k;
    int16_t a0[3] = {0, 0, 512};
    imu_init(&m);
    calibrate(&m, a0, bias);
    for (i = 0; i < 400; i++) {
        int16_t a[3];
        a[0] = (int16_t)((i & 1) ? 4 : -4);
        a[1] = (int16_t)((i & 2) ? 4 : -4);
        a[2] = (int16_t)(512 + ((i & 4) ? 4 : -4));
        CHECK(imu_feed(&m, a, bias, &out), "phys_static: sample %ld returned false", (long)i);
        for (k = 0u; k < 3u; k++) {
            int16_t want = (k == 2u) ? 512 : 0;
            CHECK(abs(out.grav[k] - want) <= 4, "phys_static: i=%ld grav[%u]=%d", (long)i, (unsigned)k, (int)out.grav[k]);
            CHECK(abs(out.lin[k] - (a[k] - out.grav[k])) == 0, "phys_static: i=%ld lin[%u]=%d is not a-grav", (long)i, (unsigned)k, (int)out.lin[k]);
            CHECK(abs(out.lin[k]) <= 8, "phys_static: i=%ld lin[%u]=%d", (long)i, (unsigned)k, (int)out.lin[k]);
        }
        CHECK(out.heading == 0u, "phys_static: heading %u, expected 0 at zero rate", (unsigned)out.heading);
    }
    /* exactly still (no noise): grav exactly (0,0,512), lin exactly 0 */
    for (i = 0; i < 50; i++) {
        CHECK(imu_feed(&m, a0, bias, &out), "phys_static: still sample returned false");
        CHECK(out.grav[0] == 0 && out.grav[1] == 0 && out.grav[2] == 512, "phys_static: still grav (%d,%d,%d)", (int)out.grav[0], (int)out.grav[1], (int)out.grav[2]);
        CHECK(out.lin[0] == 0 && out.lin[1] == 0 && out.lin[2] == 0, "phys_static: still lin (%d,%d,%d)", (int)out.lin[0], (int)out.lin[1], (int)out.lin[2]);
    }
}

/**
 * Physical check 2: constant rate R (raw counts above bias) about z with gravity on +z. Ideal heading advance per
 * sample is R*1429/8192 Q15 rad (= 0.17444*R, spec step 2; positive rate about +z gravity = heading increases).
 * The filter truncates d to an integer each sample, losing < 1 Q15 per sample, so after N samples the Q15 heading is
 * within N of ideal (mod one turn); converting to heading_u16 (x 20860/65536 ~ 0.318) gives a tolerance of
 * N*20860/65536 + 2 u16 counts (the +2 covers the final integer truncation of the mapping).
 *
 * @param rate raw gyro counts above bias (signed).
 * @param n    samples after calibration.
 * @return None.
 */
static void phys_zrate(int32_t rate, int32_t n)
{
    imu_t m;
    imu_out_t out;
    const int16_t bias[3] = {-9, 14, 33};
    const int16_t a0[3] = {0, 0, 512};
    int16_t w[3];
    int64_t ideal;
    int64_t ideal_mod;
    int32_t want;
    int32_t tol;
    int32_t i;
    imu_init(&m);
    calibrate(&m, a0, bias);
    w[0] = bias[0];
    w[1] = bias[1];
    w[2] = (int16_t)(bias[2] + rate);
    for (i = 0; i < n; i++) {
        CHECK(imu_feed(&m, a0, w, &out), "phys_zrate: returned false");
    }
    ideal = (int64_t)n * ((int64_t)rate * 1429 / 8192);
    ideal = (int64_t)n * (int64_t)rate * 1429 / 8192;
    ideal_mod = ideal % IMU_TURN;
    if (ideal_mod < 0) {
        ideal_mod += IMU_TURN;
    }
    want = (int32_t)((ideal_mod * 20860) >> 16);
    tol = (n * 20860) / 65536 + 2;
    CHECK(hd_dist(out.heading, want) <= tol, "phys_zrate: rate %ld n %ld heading %u want %ld +-%ld",
          (long)rate, (long)n, (unsigned)out.heading, (long)want, (long)tol);
    /* direction: for a small positive advance the heading is just above 0, for a negative one just below one turn */
    if (rate > 0 && n * rate < 20000) {
        CHECK(out.heading > 0u && out.heading < 20000u, "phys_zrate: positive rate must raise heading (got %u)", (unsigned)out.heading);
    }
    if (rate < 0 && -(n * rate) < 20000) {
        CHECK(out.heading > 45000u, "phys_zrate: negative rate must lower heading (got %u)", (unsigned)out.heading);
    }
    CHECK(out.grav[0] == 0 && out.grav[1] == 0 && out.grav[2] == 512, "phys_zrate: rotation about gravity moved grav (%d,%d,%d)", (int)out.grav[0], (int)out.grav[1], (int)out.grav[2]);
}

/**
 * Physical check 3: rotation about x or y with an accelerometer that follows the ideal gravity (stream from
 * gen_vectors.py, closed form 512*(0,sin,cos) / 512*(-sin,0,cos)). The filter's grav must track the ideal within
 * PHYS_ROT_TOL counts after every sample: error sources are Euler integration (|g| grows (1+d^2)^(n/2), < 1 count over
 * 150 samples at 0.006 rad/step), truncation of c/32768 and (a*64-g)/64 (< 1 count steady), and the 0.5 count rounding
 * of the ideal accelerometer; the model measures 1, the tolerance leaves margin. A wrong cross-product sign makes the
 * gyro fight the accelerometer (error > 800 counts), so this tolerance discriminates it.
 *
 * @param s    stream of (a, w, ideal g).
 * @param n    number of samples in the stream.
 * @param name label.
 * @return None.
 */
static void phys_rot(const imu_phys_t *s, int32_t n, const char *name)
{
    imu_t m;
    imu_out_t out;
    int32_t i;
    uint8_t k;
    int32_t worst = 0;
    imu_init(&m);
    for (i = 0; i < n; i++) {
        bool r = imu_feed(&m, s[i].a, s[i].w, &out);
        if (i < VEC_NCAL) {
            CHECK(!r, "%s: calibration sample returned true", name);
            continue;
        }
        CHECK(r, "%s: sample %ld returned false", name, (long)i);
        for (k = 0u; k < 3u; k++) {
            int32_t e = abs(out.grav[k] - s[i].g[k]);
            if (e > worst) {
                worst = e;
            }
        }
    }
    CHECK(worst <= PHYS_ROT_TOL, "%s: worst |grav - ideal| = %ld > %d", name, (long)worst, PHYS_ROT_TOL);
    printf("  %s: worst |grav-ideal| = %ld counts (tol %d)\n", name, (long)worst, PHYS_ROT_TOL);
}

/**
 * Physical check 4: accelerometer step with zero gyro rate (a shake / push). Gravity moves only by the 1/64
 * correction: after n samples g follows step*(1-(63/64)^n) (ideal from gen_vectors.py), within PHYS_SHAKE_TOL counts
 * (truncation of the Q6 update loses < 1 count; the model measures 1). lin must be a - grav and big right after the push.
 *
 * @return None.
 */
static void phys_shake(void)
{
    imu_t m;
    imu_out_t out;
    const int16_t bias[3] = {7, -5, 12};
    const int16_t a0[3] = {0, 0, 512};
    const int16_t step[3] = {300, -200, 512};
    int32_t i;
    uint8_t k;
    imu_init(&m);
    calibrate(&m, a0, bias);
    for (i = 0; i < SHAKE_N; i++) {
        CHECK(imu_feed(&m, step, bias, &out), "phys_shake: returned false");
        for (k = 0u; k < 3u; k++) {
            CHECK(abs(out.grav[k] - SHAKE_G[i][k]) <= PHYS_SHAKE_TOL, "phys_shake: n=%ld grav[%u]=%d ideal %d", (long)(i + 1), (unsigned)k, (int)out.grav[k], (int)SHAKE_G[i][k]);
            CHECK(out.lin[k] == step[k] - out.grav[k], "phys_shake: lin[%u] not a-grav", (unsigned)k);
        }
        if (i == 0) {
            CHECK(out.lin[0] >= 290 && out.lin[1] <= -190, "phys_shake: lin right after push (%d,%d) should be ~(295,-197)", (int)out.lin[0], (int)out.lin[1]);
        }
    }
}

/**
 * Run the whole suite.
 *
 * @return 0 when every check passed, 1 otherwise.
 */
int main(void)
{
    imu_t m;
    uint32_t gi;
    for (gi = 0u; gi < GRP_N; gi++) {
        int32_t before = g_fails;
        run_group(&m, GRP[gi].start, GRP[gi].count, GRP[gi].name);
        printf("group %-26s %6lu ops  %s\n", GRP[gi].name, (unsigned long)GRP[gi].count, g_fails == before ? "ok" : "FAIL");
    }
    {
        int32_t before = g_fails;
        phys_static();
        phys_zrate(1000, 300);       /* +0.17444 * 1000 per sample: 52200 Q15, a quarter turn+ */
        phys_zrate(-1000, 300);
        phys_zrate(5000, 600);       /* > 2 turns: wraps */
        phys_zrate(-5000, 600);
        phys_zrate(10, 20);          /* tiny rate: d = 0 (10*1429/8192 = 1.74 -> 1) */
        phys_zrate(30000, 40);       /* large rate, d = 5233 */
        phys_rot(PHYS_RX, PHYS_RX_N, "rot_x_+200");
        phys_rot(PHYS_RY, PHYS_RY_N, "rot_y_-300");
        phys_shake();
        printf("group %-26s %6s      %s\n", "physical", "-", g_fails == before ? "ok" : "FAIL");
    }
    if (g_fails != 0) {
        printf("imu tests: FAILED (%ld failures, %ld checks)\n", (long)g_fails, (long)g_checks);
        return 1;
    }
    printf("imu tests: all groups passed (%ld checks)\n", (long)g_checks);
    return 0;
}
// [END AI-GENERATED]
