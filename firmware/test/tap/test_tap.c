// [AI-GENERATED: Claude Code]
/*
 * test_tap.c - driver for the software double-tap detector (ticket TAP-1T).
 *
 * Written from the SPEC (docs/agent/hadi/briefs/MPU_spec.md section 5), not from tap.c. Behaviour is
 * observed only through tap_feed's return value. Two parts:
 *   1. generated streams (vectors.h, from gen_vectors.py + tap_ref.py): every sample's result is
 *      compared with the Python reference;
 *   2. directed checks with hand-written expectations (a test-side "rig" tracks the baseline only to
 *      build stimuli with an exact high-passed magnitude).
 * Build-time parameters TAP_THS/TAP_LIMIT/TAP_LATENCY/TAP_WINDOW come from tap.h and must equal the
 * parameters the vectors were generated for (checked below).
 * Prints one line per group and "TAP SUITE PASS|FAIL: ..." and exits 0/1 (sim16_exit on AVR).
 */
#include <stdint.h>
#include <stdio.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include "tap.h"
#include "sim16.h"
#include "vectors.h"

#if (VEC_THS != TAP_THS) || (VEC_LIMIT != TAP_LIMIT) || (VEC_LATENCY != TAP_LATENCY) || (VEC_WINDOW != TAP_WINDOW)
#error "vectors.h was generated for different TAP_* parameters than this build"
#endif

static int32_t g_checks;
static int32_t g_samples;
static int32_t g_fails;

/** Record a failed check and print a message (the format args are printed by the caller). */
#define FAIL() do { g_fails++; } while (0)

/* Directed-check rig ------------------------------------------------------------------------ */

typedef struct {
    tap_t t;
    int16_t base[3];   /* test-side baseline, to build stimuli of exact hp */
    int32_t n;         /* samples fed so far */
    int32_t ntrue;     /* number of true returns */
    int32_t first_true;
    int32_t last_true;
} rig_t;

/**
 * Reset a rig: tap_init the detector and clear the counters.
 *
 * @param g rig to reset.
 * @return None.
 */
static void rig_init(rig_t *g)
{
    memset(g, 0xA5, sizeof(*g));   /* garbage first: tap_init must fully reset the detector */
    tap_init(&g->t);
    g->base[0] = 0;
    g->base[1] = 0;
    g->base[2] = 0;
    g->n = 0;
    g->ntrue = 0;
    g->first_true = -1;
    g->last_true = -1;
}

/**
 * Feed one sample to the detector and update the rig's baseline model and counters.
 *
 * @param g rig.
 * @param x,y,z sample.
 * @return the value tap_feed returned.
 */
static bool rig_feed(rig_t *g, int16_t x, int16_t y, int16_t z)
{
    int16_t s[3];
    uint8_t a;
    bool r;
    s[0] = x;
    s[1] = y;
    s[2] = z;
    if (g->n == 0) {
        for (a = 0u; a < 3u; a++) {
            g->base[a] = s[a];
        }
    }
    for (a = 0u; a < 3u; a++) {
        int32_t hp = (int32_t)s[a] - (int32_t)g->base[a];
        g->base[a] = (int16_t)((int32_t)g->base[a] + hp / 8);
    }
    r = tap_feed(&g->t, s);
    g_samples++;
    if (r) {
        g->ntrue++;
        if (g->first_true < 0) {
            g->first_true = g->n;
        }
        g->last_true = g->n;
    }
    g->n++;
    return r;
}

/**
 * Feed n samples equal to the current baseline (hp = 0).
 *
 * @param g rig.
 * @param n count.
 * @return None.
 */
static void rig_rest(rig_t *g, int32_t n)
{
    int32_t i;
    for (i = 0; i < n; i++) {
        rig_feed(g, g->base[0], g->base[1], g->base[2]);
    }
}

/**
 * Feed n samples whose hp on one axis is exactly sign*mag.
 *
 * @param g rig.
 * @param axis 0..2.
 * @param mag hp magnitude.
 * @param n number of samples.
 * @param sign +1, -1, or 0 to pick (per sample) the sign that keeps the sample in range.
 * @return None.
 */
static void rig_spike(rig_t *g, uint8_t axis, int32_t mag, int32_t n, int8_t sign)
{
    int32_t i;
    for (i = 0; i < n; i++) {
        int16_t s[3];
        int32_t sg = sign;
        if (sg == 0) {
            sg = (g->base[axis] >= 0) ? -1 : 1;
        }
        s[0] = g->base[0];
        s[1] = g->base[1];
        s[2] = g->base[2];
        s[axis] = (int16_t)((int32_t)s[axis] + sg * mag);
        rig_feed(g, s[0], s[1], s[2]);
    }
}

/**
 * Directed double-tap case: prime at `first`, 2 rests, tap1, gap rests, tap2, 3 rests. Checks that
 * tap_feed returned true exactly once, on the first sample after tap 2, iff the spec says so.
 *
 * @param group name of the check group (for the failure message).
 * @param first priming sample.
 * @param axis axis of both taps.
 * @param len1 above samples in tap 1.
 * @param gap samples from b0 up to (not including) tap 2's first sample.
 * @param len2 above samples in tap 2.
 * @param mag1 hp magnitude of tap 1.
 * @param mag2 hp magnitude of tap 2.
 * @param s1 sign of tap 1 (0 = auto).
 * @param s2 sign of tap 2 (0 = auto).
 * @return None (updates the global counters).
 */
static void dcase(const char *group, const int16_t first[3], uint8_t axis, int32_t len1, int32_t gap,
                  int32_t len2, int32_t mag1, int32_t mag2, int8_t s1, int8_t s2)
{
    rig_t g;
    int32_t end;
    bool ok = (mag1 >= TAP_THS) && (len1 <= TAP_LIMIT) && (mag2 >= TAP_THS) && (len2 <= TAP_LIMIT) &&
              (gap >= TAP_LATENCY + 1) && (gap <= TAP_LATENCY + TAP_WINDOW);
    bool good;
    rig_init(&g);
    rig_feed(&g, first[0], first[1], first[2]);
    rig_rest(&g, 2);
    rig_spike(&g, axis, mag1, len1, s1);
    rig_rest(&g, gap);
    rig_spike(&g, axis, mag2, len2, s2);
    end = g.n;                       /* index of the first sample after tap 2 */
    rig_rest(&g, 3);
    g_checks++;
    good = ok ? ((g.ntrue == 1) && (g.first_true == end)) : (g.ntrue == 0);
    if (!good) {
        FAIL();
        printf("FAIL %s: len1=%ld gap=%ld len2=%ld mag1=%ld mag2=%ld axis=%u s1=%d s2=%d: expected %s, "
               "ntrue=%ld first_true=%ld (end=%ld)\n", group, (long)len1, (long)gap, (long)len2,
               (long)mag1, (long)mag2, (unsigned)axis, (int)s1, (int)s2,
               ok ? "one true at end" : "no true", (long)g.ntrue, (long)g.first_true, (long)end);
    }
}

/**
 * Print the result line of one directed group.
 *
 * @param name group name.
 * @param fails_before value of g_fails before the group.
 * @param checks_before value of g_checks before the group.
 * @return None.
 */
static void group_done(const char *name, int32_t fails_before, int32_t checks_before)
{
    printf("%s %s (%ld checks)\n", (g_fails == fails_before) ? "PASS" : "FAIL", name,
           (long)(g_checks - checks_before));
}

#define M_DEF ((int32_t)TAP_THS + 232)

/**
 * Directed checks of the spec's boundary consequences.
 *
 * @return None.
 */
static void directed(void)
{
    static const int16_t ZERO[3] = {0, 0, 0};
    int32_t f0, c0, i, len, gap;
    uint8_t ax;
    int8_t sg;

    f0 = g_fails; c0 = g_checks;
    for (len = 1; len <= TAP_LIMIT + 3; len++) {   /* a tap of 1..LIMIT samples, 5+ is no tap */
        dcase("len1", ZERO, 0, len, TAP_LATENCY + 1, 1, M_DEF, M_DEF, 0, 0);
        dcase("len2", ZERO, 0, 1, TAP_LATENCY + 1, len, M_DEF, M_DEF, 0, 0);
        dcase("len1+len2", ZERO, 1, len, TAP_LATENCY + 5, len, M_DEF, M_DEF, 0, 0);
    }
    dcase("len1 long", ZERO, 0, 40, TAP_LATENCY + 1, 1, M_DEF, M_DEF, 0, 0);
    dcase("len2 long", ZERO, 0, 1, TAP_LATENCY + 1, 40, M_DEF, M_DEF, 0, 0);
    group_done("tap length (single spike of 1..LIMIT samples is a tap, longer is not)", f0, c0);

    f0 = g_fails; c0 = g_checks;                   /* exact second-tap boundaries */
    for (gap = 1; gap <= 2 * (TAP_LATENCY + TAP_WINDOW); gap++) {
        dcase("gap", ZERO, 0, 1, gap, 1, M_DEF, M_DEF, 0, 0);
    }
    dcase("gap LATENCY", ZERO, 0, 1, TAP_LATENCY, 1, M_DEF, M_DEF, 0, 0);
    dcase("gap LATENCY+1", ZERO, 0, 1, TAP_LATENCY + 1, 1, M_DEF, M_DEF, 0, 0);
    dcase("gap LATENCY+WINDOW", ZERO, 0, 1, TAP_LATENCY + TAP_WINDOW, 1, M_DEF, M_DEF, 0, 0);
    dcase("gap LATENCY+WINDOW+1", ZERO, 0, 1, TAP_LATENCY + TAP_WINDOW + 1, 1, M_DEF, M_DEF, 0, 0);
    dcase("gap max taps", ZERO, 0, TAP_LIMIT, TAP_LATENCY + TAP_WINDOW, TAP_LIMIT, M_DEF, M_DEF, 0, 0);
    group_done("second-tap window boundaries (gap LATENCY+1..LATENCY+WINDOW)", f0, c0);

    f0 = g_fails; c0 = g_checks;                   /* each axis, both signs, on either tap */
    for (ax = 0u; ax < 3u; ax++) {
        for (sg = -1; sg <= 1; sg = (int8_t)(sg + 2)) {
            dcase("axis/sign", ZERO, ax, 1, TAP_LATENCY + 1, 1, M_DEF, M_DEF, sg, sg);
            dcase("axis/sign mixed", ZERO, ax, 2, TAP_LATENCY + 3, 2, M_DEF, M_DEF, sg, (int8_t)-sg);
        }
    }
    group_done("each axis and both signs trigger", f0, c0);

    f0 = g_fails; c0 = g_checks;                   /* threshold: TAP_THS counts is above, TAP_THS-1 is not */
    for (ax = 0u; ax < 3u; ax++) {
        for (sg = -1; sg <= 1; sg = (int8_t)(sg + 2)) {
            dcase("thr ==", ZERO, ax, 1, TAP_LATENCY + 1, 1, TAP_THS, TAP_THS, sg, sg);
            dcase("thr tap1 -1", ZERO, ax, 1, TAP_LATENCY + 1, 1, TAP_THS - 1, TAP_THS, sg, sg);
            dcase("thr tap2 -1", ZERO, ax, 1, TAP_LATENCY + 1, 1, TAP_THS, TAP_THS - 1, sg, sg);
            dcase("thr +1", ZERO, ax, 1, TAP_LATENCY + 1, 1, TAP_THS + 1, TAP_THS + 1, sg, sg);
            dcase("thr multi-sample ==", ZERO, ax, TAP_LIMIT, TAP_LATENCY + 1, TAP_LIMIT, TAP_THS, TAP_THS, sg, sg);
        }
    }
    group_done("threshold exactly TAP_THS counts, TAP_THS-1 does not", f0, c0);

    f0 = g_fails; c0 = g_checks;                   /* truncation toward zero (floor would be off by one) */
    for (sg = -1; sg <= 1; sg = (int8_t)(sg + 2)) {
        int8_t s2;
        for (s2 = -1; s2 <= 1; s2 = (int8_t)(s2 + 2)) {
            dcase("trunc +233", ZERO, 0, 1, TAP_LATENCY + 1, 1, M_DEF + 1, TAP_THS, sg, s2);
            dcase("trunc +231", ZERO, 1, 1, TAP_LATENCY + 1, 1, M_DEF - 1, TAP_THS, sg, s2);
            dcase("trunc, below", ZERO, 2, 1, TAP_LATENCY + 1, 1, M_DEF + 1, TAP_THS - 1, sg, s2);
        }
    }
    group_done("baseline update truncates toward zero", f0, c0);

    f0 = g_fails; c0 = g_checks;                   /* priming */
    {
        static const int16_t BIG[3] = {2000, -1800, 1500};
        static const int16_t MAXP[3] = {2047, 2047, 2047};
        static const int16_t MAXN[3] = {-2048, -2048, -2048};
        rig_t g;
        rig_init(&g);
        g_checks++;
        if (rig_feed(&g, 2047, 2047, 2047)) { FAIL(); printf("FAIL prime: true on sample 1\n"); }
        rig_rest(&g, 60);
        g_checks++;
        if (g.ntrue != 0) { FAIL(); printf("FAIL prime: constant big stream gave a tap\n"); }
        dcase("prime BIG x", BIG, 0, 1, TAP_LATENCY + 1, 1, M_DEF, M_DEF, 0, 0);
        dcase("prime BIG y", BIG, 1, 1, TAP_LATENCY + 1, 1, M_DEF, M_DEF, 0, 0);
        dcase("prime BIG z", BIG, 2, 2, TAP_LATENCY + 9, 2, M_DEF, M_DEF, 0, 0);
        dcase("prime MAXP", MAXP, 0, 1, TAP_LATENCY + 1, 1, M_DEF, M_DEF, 0, 0);
        dcase("prime MAXN", MAXN, 2, 1, TAP_LATENCY + 1, 1, M_DEF, M_DEF, 0, 0);
    }
    group_done("priming: first sample is the baseline (hp = 0), big constant is no tap", f0, c0);

    f0 = g_fails; c0 = g_checks;                   /* triple / quadruple taps, true once per pair */
    {
        rig_t g;
        int32_t end2;
        rig_init(&g);
        rig_feed(&g, 0, 0, 0);
        rig_rest(&g, 2);
        rig_spike(&g, 0, M_DEF, 1, 0);
        rig_rest(&g, TAP_LATENCY + 1);
        rig_spike(&g, 1, M_DEF, 1, 0);
        end2 = g.n;
        rig_rest(&g, TAP_LATENCY + 1);
        rig_spike(&g, 2, M_DEF, 1, 0);          /* third tap: alone, no double */
        rig_rest(&g, 5);
        g_checks++;
        if (!((g.ntrue == 1) && (g.first_true == end2))) { FAIL(); printf("FAIL triple tap: ntrue=%ld\n", (long)g.ntrue); }
        rig_rest(&g, TAP_LATENCY + 1);
        rig_spike(&g, 0, M_DEF, 1, 0);          /* fourth tap: completes a second pair with the third */
        rig_rest(&g, 3);
        g_checks++;
        if (g.ntrue != 2) { FAIL(); printf("FAIL quad tap: ntrue=%ld expected 2\n", (long)g.ntrue); }
        g_checks++;
        if (g.last_true != g.n - 3) { FAIL(); printf("FAIL quad tap: second true at %ld expected %ld\n", (long)g.last_true, (long)(g.n - 3)); }
    }
    group_done("triple tap gives one double, quad gives two", f0, c0);

    f0 = g_fails; c0 = g_checks;                   /* QUIET: a too-long first tap, then a normal pair */
    {
        rig_t g;
        rig_init(&g);
        rig_feed(&g, 0, 0, 0);
        rig_rest(&g, 2);
        rig_spike(&g, 0, M_DEF, TAP_LIMIT + 3, 0);
        rig_rest(&g, 1);
        rig_spike(&g, 0, M_DEF, 1, 0);          /* one tap alone after QUIET ended */
        rig_rest(&g, TAP_LATENCY + 1);
        rig_spike(&g, 0, M_DEF, 1, 0);
        i = g.n;
        rig_rest(&g, 3);
        g_checks++;
        if (!((g.ntrue == 1) && (g.first_true == i))) { FAIL(); printf("FAIL quiet: ntrue=%ld first=%ld expected one at %ld\n", (long)g.ntrue, (long)g.first_true, (long)i); }
        /* above samples keep QUIET; it ends only on a below sample */
        rig_init(&g);
        rig_feed(&g, 0, 0, 0);
        rig_rest(&g, 2);
        rig_spike(&g, 0, M_DEF, TAP_LIMIT + 1, 0);
        rig_spike(&g, 0, M_DEF, 25, 0);
        rig_rest(&g, TAP_LATENCY + 1);
        rig_spike(&g, 0, M_DEF, 1, 0);
        rig_rest(&g, 3);
        g_checks++;
        if (g.ntrue != 0) { FAIL(); printf("FAIL quiet long: ntrue=%ld\n", (long)g.ntrue); }
    }
    group_done("QUIET until the first below-threshold sample", f0, c0);

    f0 = g_fails; c0 = g_checks;                   /* slow swing: triangle wave of 1.2*THS, period 200 */
    {
        rig_t g;
        int32_t amp = ((int32_t)TAP_THS * 6) / 5;
        int32_t step = (amp * 4) / 200;
        int32_t v = 0;
        int32_t dir = 1;
        rig_init(&g);
        for (i = 0; i < 800; i++) {
            if (v + step * dir > amp) { dir = -1; }
            if (v + step * dir < -amp) { dir = 1; }
            v += step * dir;
            rig_feed(&g, (int16_t)v, (int16_t)(-v), (int16_t)(v / 2));
        }
        g_checks++;
        if (g.ntrue != 0) { FAIL(); printf("FAIL swing: ntrue=%ld\n", (long)g.ntrue); }
    }
    group_done("slow swing is no tap", f0, c0);

    f0 = g_fails; c0 = g_checks;                   /* extremes: no overflow, no crash, deterministic */
    {
        rig_t g;
        rig_init(&g);
        for (i = 0; i < 64; i++) {
            if ((i & 1) != 0) { rig_feed(&g, -2048, 2047, -2048); } else { rig_feed(&g, 2047, -2048, 2047); }
        }
        rig_feed(&g, -2048, -2048, -2048);
        rig_rest(&g, TAP_LATENCY + TAP_WINDOW + 10);
        g_checks++;
        if (g.ntrue != 0) { FAIL(); printf("FAIL extreme: ntrue=%ld (alternating +-2048 is one long QUIET gesture)\n", (long)g.ntrue); }
    }
    group_done("extreme +-2048 alternation (|hp| up to 4095)", f0, c0);
}

/**
 * Compare every generated stream against the Python reference's expected double-tap indices.
 *
 * @return None.
 */
static void vectors(void)
{
    uint16_t k;
    for (k = 0u; k < (uint16_t)NSTREAMS; k++) {
        const vec_stream_t *st = &STREAMS[k];
        tap_t t;
        int32_t idx = 0;
        uint16_t e = 0u;
        uint16_t sg;
        int32_t bad = 0;
        tap_init(&t);
        for (sg = 0u; sg < st->nseg; sg++) {
            uint16_t r;
            int16_t s[3];
            s[0] = st->seg[sg].v[0];
            s[1] = st->seg[sg].v[1];
            s[2] = st->seg[sg].v[2];
            for (r = 0u; r < st->seg[sg].n; r++) {
                bool want = (e < st->nexp) && ((int32_t)st->exp[e] == idx);
                bool got = tap_feed(&t, s);
                if (want) { e++; }
                g_checks++;
                g_samples++;
                if (got != want) {
                    bad++;
                    if (bad <= 3) {
                        g_fails++;
                        printf("FAIL stream %u %s: sample %ld got %d expected %d\n", (unsigned)k,
                               (st->name != NULL) ? st->name : "", (long)idx, (int)got, (int)want);
                    }
                }
                idx++;
            }
        }
        if (bad == 0) {
            if (st->name != NULL) {
                printf("PASS vec %s (%u samples, %u taps)\n", st->name, (unsigned)st->total, (unsigned)st->nexp);
            } else {
                printf("PASS vec #%u (%u samples, %u taps)\n", (unsigned)k, (unsigned)st->total, (unsigned)st->nexp);
            }
        }
    }
}

/**
 * Entry point: run directed checks, then the generated vectors; exit 0 only if everything passed.
 *
 * @return 0 on success, 1 on failure.
 */
int main(void)
{
    sim16_init();
    printf("tap suite: THS=%d LIMIT=%d LATENCY=%d WINDOW=%d\n", (int)TAP_THS, (int)TAP_LIMIT,
           (int)TAP_LATENCY, (int)TAP_WINDOW);
    directed();
    vectors();
    printf("TAP SUITE %s: %ld checks, %ld samples, %ld failures\n", (g_fails == 0) ? "PASS" : "FAIL",
           (long)g_checks, (long)g_samples, (long)g_fails);
    sim16_exit((g_fails == 0) ? 0 : 1);
    return (g_fails == 0) ? 0 : 1;
}
// [END AI-GENERATED]
