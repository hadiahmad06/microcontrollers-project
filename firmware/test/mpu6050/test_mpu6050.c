// [AI-GENERATED: Claude Code]
/*
 * test_mpu6050.c - tests for mpu6050.c (ticket MPU-1T), written from MPU_spec.md (sections 0-4)
 * only, never from the implementation. Pure C: prints "PASS <group>" / "FAIL <group>" lines and
 * exits 0 only if every check passed. Built for the host (32-bit int) and for sim16 (avr-gcc,
 * 16-bit int, simavr), so every conversion is explicit and nothing assumes int is 32 bits.
 *
 * Oracles are independent of the driver: the unpacked value comes from floor division, not ">>";
 * the drain schedule comes from a closed form over whole samples (model_drain), not from the
 * spec's loop; the soak test keeps its own counting model of the FIFO.
 *
 * Judgement calls where the spec is silent (not asserted): *more on a bus error. Amended 2026-12-02
 * (ticket MPU-2T): a failed FIFO burst resets the FIFO (*overrun = 1) and a failed reset sets a
 * resync flag, see t_drain_bus.
 */
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include "sim16.h"
#include "fake_mpu6050.h"
#include "mpu6050.h"
#include "mpu6050_hal.h"

/* ---------------------------------------------------------------- tiny test framework */

static uint32_t g_checks;
static uint16_t g_fails;
static uint16_t g_group_start;
static uint16_t g_c1, g_c2;          /* case parameters printed with a failure */
static const char *g_group = "";

/**
 * Record one check result; prints the first few failures of a group.
 *
 * @param ok Non-zero if the check passed.
 * @param line Source line of the check.
 * @param expr Source text of the check (empty on sim16 to save RAM).
 * @return None.
 */
static void check(uint8_t ok, uint16_t line, const char *expr)
{
    g_checks++;
    if (!ok) {
        g_fails++;
        if ((uint16_t)(g_fails - g_group_start) <= 8u) {
            printf("  FAIL %s line %u (case %u,%u) %s\n", g_group, (unsigned)line,
                   (unsigned)g_c1, (unsigned)g_c2, expr);
        }
    }
}
#ifdef __AVR__
#define CHECK(c) check((uint8_t)((c) ? 1 : 0), (uint16_t)__LINE__, "")
#else
#define CHECK(c) check((uint8_t)((c) ? 1 : 0), (uint16_t)__LINE__, #c)
#endif

/**
 * Start a named test group.
 *
 * @param name Group name printed with its result.
 * @return None.
 */
static void group_begin(const char *name)
{
    g_group = name;
    g_group_start = g_fails;
    g_c1 = 0u;
    g_c2 = 0u;
}

/**
 * Finish the current group and print its PASS / FAIL line.
 *
 * @return None.
 */
static void group_end(void)
{
    if (g_fails == g_group_start) {
        printf("PASS %s\n", g_group);
    } else {
        printf("FAIL %s (%u checks failed)\n", g_group, (unsigned)(g_fails - g_group_start));
    }
}

/* ---------------------------------------------------------------- oracles */

static const board_axes_t AX_ID   = {{0u, 1u, 2u}, {1, 1, 1}};
static const board_axes_t AX_CYC  = {{1u, 2u, 0u}, {-1, 1, -1}};   /* 3-cycle + flips */

/**
 * Reference value of a raw 16-bit big-endian word: signed 16-bit number divided by 16, rounded
 * down (floor division, deliberately not ">>").
 *
 * @param word Raw word (H << 8 | L).
 * @return Floor(signed(word) / 16), -2048..2047.
 */
static int16_t model_value(uint16_t word)
{
    int32_t sw = (word >= 32768u) ? ((int32_t)word - 65536) : (int32_t)word;
    int32_t q = sw / 16;
    if ((sw % 16) < 0) { q--; }
    return (int16_t)q;
}

/**
 * Reference axis remap (spec section 1): src > 2 acts as 0, only sign -1 negates, a negated
 * -2048 is clamped to 2047.
 *
 * @param v Decoded X, Y, Z.
 * @param ax Table or NULL (identity).
 * @param out Remapped values.
 * @return None.
 */
static void model_axes(const int16_t v[3], const board_axes_t *ax, int16_t out[3])
{
    uint8_t k;
    for (k = 0u; k < 3u; k++) {
        int32_t s = (ax != NULL) ? (int32_t)ax->src[k] : (int32_t)k;
        int32_t x;
        if (s > 2) { s = 0; }
        x = (int32_t)v[s];
        if (ax != NULL && ax->sign[k] == -1) { x = -x; }
        if (x > 2047) { x = 2047; }
        out[k] = (int16_t)x;
    }
}

/**
 * Expected delivered sample number seq (the fake's deterministic sample) after remap.
 *
 * @param seq Sample sequence number.
 * @param ax Axis table or NULL.
 * @param out Three expected values.
 * @return None.
 */
static void model_sample(uint16_t seq, const board_axes_t *ax, int16_t out[3])
{
    int16_t v[3];
    uint8_t a;
    for (a = 0u; a < 3u; a++) { v[a] = model_value(fake_sample_word(seq, a)); }
    model_axes(v, ax, out);
}

/**
 * Closed-form drain schedule over whole samples (spec section 4, no arrivals): n <= 15 is sent in
 * one burst; otherwise floor(n / 16) bursts of 16, at most 4, the rest stays for the next call;
 * more is set only if a fifth burst would have been needed.
 *
 * @param n Whole samples in the FIFO.
 * @param delivered Out: samples delivered.
 * @param bursts Out: bursts made.
 * @param more Out: expected *more.
 * @return None.
 */
static void model_drain(uint16_t n, uint16_t *delivered, uint8_t *bursts, bool *more)
{
    *more = false;
    if (n == 0u) {
        *delivered = 0u; *bursts = 0u;
    } else if (n < 16u) {
        *delivered = n; *bursts = 1u;
    } else {
        uint16_t b = (uint16_t)(n / 16u);
        if (b > 4u) { b = 4u; *more = true; }
        *delivered = (uint16_t)(16u * b);
        *bursts = (uint8_t)b;
    }
}

/* ---------------------------------------------------------------- drain helpers */

/** Callback context: the next expected sequence number and counters. */
typedef struct {
    uint16_t seq;              /**< sequence number the next sample must have */
    uint16_t n;                /**< samples received */
    uint16_t bad;              /**< samples that did not match */
    const board_axes_t *ax;    /**< axis table the driver was initialised with */
} cctx_t;

static uint8_t g_ov;
static bool g_more;

/**
 * Sample callback: compares the sample to the expected next one and advances the sequence.
 *
 * @param s Remapped sample from the driver.
 * @param ctx Pointer to a cctx_t.
 * @return None.
 */
static void on_sample(const int16_t s[3], void *ctx)
{
    cctx_t *c = (cctx_t *)ctx;
    int16_t e[3];
    model_sample(c->seq, c->ax, e);
    if (s[0] != e[0] || s[1] != e[1] || s[2] != e[2]) { c->bad++; }
    c->seq++;
    c->n++;
}

/**
 * Prepare a callback context.
 *
 * @param c Context.
 * @param seq First expected sequence number.
 * @param ax Axis table or NULL.
 * @return None.
 */
static void cctx_init(cctx_t *c, uint16_t seq, const board_axes_t *ax)
{
    c->seq = seq;
    c->n = 0u;
    c->bad = 0u;
    c->ax = ax;
}

/**
 * Call mpu6050_drain with the outputs pre-poisoned (overrun = 0x5A, more = true), so a driver
 * that forgets to clear them is caught. Results land in g_ov / g_more.
 *
 * @param c Callback context.
 * @return Return value of mpu6050_drain.
 */
static int16_t drain(cctx_t *c)
{
    g_ov = 0x5Au;
    g_more = true;
    return mpu6050_drain(on_sample, c, &g_ov, &g_more);
}

/**
 * Fresh fake at addr and a successful init, log cleared.
 *
 * @param addr 0x68 or 0x69.
 * @param ax Axis table or NULL.
 * @return None.
 */
static void ready(uint8_t addr, const board_axes_t *ax)
{
    fake_reset(addr);
    CHECK(mpu6050_init(ax) == MPU6050_OK);
    fake_clear_log();
}

/**
 * Assert that log entry i is a given call.
 *
 * @param i Log index.
 * @param rd 1 = read, 0 = write.
 * @param addr Expected 7-bit address.
 * @param reg Expected register.
 * @param n Expected byte count.
 * @return None.
 */
static void expect_txn(uint16_t i, uint8_t rd, uint8_t addr, uint8_t reg, uint8_t n)
{
    if (i >= fake_log_count()) { CHECK(0); return; }
    {
        const fake_txn_t *t = fake_log_get(i);
        CHECK(t->is_read == rd && t->addr == addr && t->reg == reg && t->n == n);
    }
}

/**
 * Assert that log entry i is a write of a given value.
 *
 * @param i Log index.
 * @param addr Expected address.
 * @param reg Expected register.
 * @param val Expected value.
 * @return None.
 */
static void expect_write(uint16_t i, uint8_t addr, uint8_t reg, uint8_t val)
{
    if (i >= fake_log_count()) { CHECK(0); return; }
    expect_txn(i, 0u, addr, reg, 1u);
    CHECK(fake_log_get(i)->val == val);
}

/* ---------------------------------------------------------------- unpack */

/**
 * Pack three raw words into FIFO byte order (high byte first).
 *
 * @param x X word.
 * @param y Y word.
 * @param z Z word.
 * @param b Six bytes out.
 * @return None.
 */
static void pack(uint16_t x, uint16_t y, uint16_t z, uint8_t b[6])
{
    b[0] = (uint8_t)(x >> 8); b[1] = (uint8_t)(x & 0xFFu);
    b[2] = (uint8_t)(y >> 8); b[3] = (uint8_t)(y & 0xFFu);
    b[4] = (uint8_t)(z >> 8); b[5] = (uint8_t)(z & 0xFFu);
}

/** Literal extremes and byte order, then every raw word against the floor-division oracle. */
static void t_unpack_values(void)
{
    uint8_t b[6];
    int16_t o[3];
    uint32_t w;
    uint16_t step;
    static const struct { uint16_t w; int16_t v; } lit[] = {
        {0x7FFFu, 2047}, {0x8000u, -2048}, {0xFFFFu, -1}, {0x0000u, 0}, {0x0010u, 1},
        {0x000Fu, 0}, {0xFFF0u, -1}, {0xFFEFu, -2}, {0x1234u, 291}, {0x3412u, 833},
        {0x8001u, -2048}, {0x7FF0u, 2047}, {0x7FEFu, 2046}, {0x0800u, 128}, {0xF800u, -128}
    };
    uint8_t i;
    for (i = 0u; i < (uint8_t)(sizeof lit / sizeof lit[0]); i++) {
        g_c1 = lit[i].w;
        pack(lit[i].w, 0u, 0u, b);
        mpu6050_unpack(b, NULL, o);
        CHECK(o[0] == lit[i].v);
    }
    /* byte order: high byte first, per axis, three different axes */
    pack(0x1230u, 0xF000u, 0x8000u, b);
    mpu6050_unpack(b, NULL, o);
    CHECK(o[0] == 291 && o[1] == -256 && o[2] == -2048);
#ifdef __AVR__
    step = 5u;
#else
    step = 1u;
#endif
    for (w = 0u; w < 65536u; w += step) {
        pack((uint16_t)w, (uint16_t)(0x1234u + w), (uint16_t)(w ^ 0xA5A5u), b);
        mpu6050_unpack(b, NULL, o);
        g_c1 = (uint16_t)w;
        CHECK(o[0] == model_value((uint16_t)w));
        CHECK(o[1] == model_value((uint16_t)(0x1234u + w)));
        CHECK(o[2] == model_value((uint16_t)(w ^ 0xA5A5u)));
    }
}

/** Axis remap: src, sign, src > 2, odd signs, clamp, NULL table, untouched fourth element. */
static void t_unpack_axes(void)
{
    uint8_t b[6];
    int16_t o[4];
    static const board_axes_t swap  = {{1u, 2u, 0u}, {1, 1, 1}};
    static const board_axes_t neg   = {{0u, 1u, 2u}, {-1, -1, -1}};
    static const board_axes_t bsrc  = {{3u, 255u, 2u}, {1, 1, 1}};
    static const board_axes_t bsrcn = {{7u, 4u, 9u}, {-1, -1, -1}};
    static const board_axes_t oddsg = {{0u, 1u, 2u}, {0, 2, -2}};
    static const board_axes_t oddsh = {{0u, 1u, 2u}, {127, -128, 1}};
    static const board_axes_t mixed = {{2u, 2u, 0u}, {-1, 1, -1}};
    pack(0x1230u, 0xF000u, 0x8000u, b);     /* decoded: X 291, Y -256, Z -2048 */
    o[3] = 12345;
    mpu6050_unpack(b, &AX_ID, o);
    CHECK(o[0] == 291 && o[1] == -256 && o[2] == -2048 && o[3] == 12345);
    mpu6050_unpack(b, NULL, o);
    CHECK(o[0] == 291 && o[1] == -256 && o[2] == -2048);
    mpu6050_unpack(b, &swap, o);
    CHECK(o[0] == -256 && o[1] == -2048 && o[2] == 291);
    mpu6050_unpack(b, &neg, o);                      /* -(-2048) clamps to 2047 */
    CHECK(o[0] == -291 && o[1] == 256 && o[2] == 2047);
    mpu6050_unpack(b, &bsrc, o);                     /* src > 2 acts as 0 */
    CHECK(o[0] == 291 && o[1] == 291 && o[2] == -2048);
    mpu6050_unpack(b, &bsrcn, o);
    CHECK(o[0] == -291 && o[1] == -291 && o[2] == -291);
    mpu6050_unpack(b, &oddsg, o);                    /* sign other than -1 acts as +1 */
    CHECK(o[0] == 291 && o[1] == -256 && o[2] == -2048);
    mpu6050_unpack(b, &oddsh, o);
    CHECK(o[0] == 291 && o[1] == -256 && o[2] == -2048);
    mpu6050_unpack(b, &mixed, o);
    CHECK(o[0] == 2047 && o[1] == -2048 && o[2] == -291);
    mpu6050_unpack(b, &AX_CYC, o);
    CHECK(o[0] == 256 && o[1] == -2048 && o[2] == -291);
    /* all-minimum sample: every negation clamps */
    pack(0x8000u, 0x8000u, 0x8000u, b);
    mpu6050_unpack(b, &neg, o);
    CHECK(o[0] == 2047 && o[1] == 2047 && o[2] == 2047);
    mpu6050_unpack(b, &AX_ID, o);
    CHECK(o[0] == -2048 && o[1] == -2048 && o[2] == -2048);
    pack(0x7FFFu, 0x7FFFu, 0x7FFFu, b);
    mpu6050_unpack(b, &neg, o);
    CHECK(o[0] == -2047 && o[1] == -2047 && o[2] == -2047);
}

/* ---------------------------------------------------------------- fake self-check */

/** The fake itself against the spec facts (so a bug in the fake cannot hide a driver bug). */
static void t_fake_self(void)
{
    uint8_t b[16];
    uint8_t s[6];
    uint16_t i;
    fake_reset(0x68u);
    CHECK(mpu6050_hal_read(0x68u, 0x75u, b, 1u) == 0 && b[0] == 0x68u);
    CHECK(mpu6050_hal_read(0x69u, 0x75u, b, 1u) < 0);
    CHECK(mpu6050_hal_write(0x69u, 0x6Bu, 0u) < 0);
    CHECK(mpu6050_hal_read(0x68u, 0x6Bu, b, 3u) == 0 && b[0] == 0x40u && b[1] == 0u && b[2] == 0u);
    CHECK(mpu6050_hal_read(0x68u, 0x19u, b, 16u) == 0);
    for (i = 0u; i < 16u; i++) { CHECK(b[i] == 0u); }
    /* read-only registers */
    CHECK(mpu6050_hal_write(0x68u, 0x75u, 0x11u) == 0);
    CHECK(mpu6050_hal_write(0x68u, 0x3Au, 0xFFu) == 0);
    CHECK(mpu6050_hal_write(0x68u, 0x72u, 0xFFu) == 0);
    CHECK(mpu6050_hal_write(0x68u, 0x73u, 0xFFu) == 0);
    (void)mpu6050_hal_read(0x68u, 0x72u, b, 2u);
    CHECK(b[0] == 0u && b[1] == 0u);
    (void)mpu6050_hal_read(0x68u, 0x75u, b, 1u);
    CHECK(b[0] == 0x68u);
    (void)mpu6050_hal_read(0x68u, 0x3Au, b, 1u);
    CHECK(b[0] == 0u);
    /* writable register keeps its value */
    CHECK(mpu6050_hal_write(0x68u, 0x1Cu, 0x08u) == 0);
    (void)mpu6050_hal_read(0x68u, 0x1Cu, b, 1u);
    CHECK(b[0] == 0x08u);
    /* gating: asleep, FIFO_EN off, FIFO bit off */
    CHECK(fake_push_samples(3u) == 0u && fake_fifo_bytes() == 0u);
    (void)mpu6050_hal_write(0x68u, 0x6Bu, 0x08u);
    (void)mpu6050_hal_write(0x68u, 0x6Au, 0x40u);
    CHECK(fake_push_samples(3u) == 0u);                       /* FIFO_EN reg bit 3 clear */
    (void)mpu6050_hal_write(0x68u, 0x23u, 0x08u);
    CHECK(fake_push_samples(3u) == 3u && fake_fifo_bytes() == 18u);
    (void)mpu6050_hal_read(0x68u, 0x72u, b, 2u);
    CHECK(b[0] == 0u && b[1] == 18u);
    (void)mpu6050_hal_write(0x68u, 0x6Bu, 0x48u);             /* asleep again */
    CHECK(fake_push_samples(1u) == 0u && fake_fifo_bytes() == 18u);
    (void)mpu6050_hal_write(0x68u, 0x6Bu, 0x08u);
    /* FIFO read: sample bytes in order, no auto-increment out of FIFO_R_W */
    (void)mpu6050_hal_read(0x68u, 0x74u, b, 12u);
    fake_sample_bytes(0u, s);
    for (i = 0u; i < 6u; i++) { CHECK(b[i] == s[i]); }
    fake_sample_bytes(1u, s);
    for (i = 0u; i < 6u; i++) { CHECK(b[6u + i] == s[i]); }
    CHECK(fake_fifo_bytes() == 6u);
    (void)mpu6050_hal_read(0x68u, 0x74u, b, 6u);
    fake_sample_bytes(2u, s);
    for (i = 0u; i < 6u; i++) { CHECK(b[i] == s[i]); }
    /* empty FIFO: last byte read again */
    (void)mpu6050_hal_read(0x68u, 0x74u, b, 3u);
    CHECK(b[0] == s[5] && b[1] == s[5] && b[2] == s[5]);
    /* overflow: oldest bytes lost, flag set, clears when read, count 1024 = 4:0 */
    (void)mpu6050_hal_read(0x68u, 0x3Au, b, 1u);
    CHECK(fake_push_samples(171u) == 171u);
    CHECK(fake_fifo_bytes() == 1024u && fake_dropped() == 2u);
    (void)mpu6050_hal_read(0x68u, 0x72u, b, 2u);
    CHECK(b[0] == 4u && b[1] == 0u);
    (void)mpu6050_hal_read(0x68u, 0x3Au, b, 1u);
    CHECK(b[0] == 0x10u);
    (void)mpu6050_hal_read(0x68u, 0x3Au, b, 1u);
    CHECK(b[0] == 0u);
    (void)mpu6050_hal_read(0x68u, 0x74u, b, 1u);              /* first surviving byte = byte 2 of sample 3 */
    fake_sample_bytes(3u, s);
    CHECK(b[0] == s[2]);
    /* USER_CTRL: reset only if FIFO_EN is 0 in the written value; bit 2 never reads back */
    (void)mpu6050_hal_write(0x68u, 0x6Au, 0x44u);
    CHECK(fake_fifo_bytes() == 1023u);
    (void)mpu6050_hal_read(0x68u, 0x6Au, b, 1u);
    CHECK(b[0] == 0x40u);
    (void)mpu6050_hal_write(0x68u, 0x6Au, 0x04u);
    CHECK(fake_fifo_bytes() == 0u);
    (void)mpu6050_hal_read(0x68u, 0x6Au, b, 1u);
    CHECK(b[0] == 0x00u && fake_fifo_active() == 0u);
    (void)mpu6050_hal_write(0x68u, 0x6Au, 0x40u);
    CHECK(fake_fifo_active() == 1u);
    /* faults */
    fake_corrupt_readback(0x6Cu, 2u);
    (void)mpu6050_hal_write(0x68u, 0x6Cu, 0x07u);
    (void)mpu6050_hal_read(0x68u, 0x6Cu, b, 1u);
    CHECK(b[0] == 0x07u);
    (void)mpu6050_hal_read(0x68u, 0x6Cu, b, 1u);
    CHECK(b[0] == 0x06u);
    (void)mpu6050_hal_read(0x68u, 0x6Cu, b, 1u);
    CHECK(b[0] == 0x07u);
    fake_clear_log();
    fake_fail_after(2u);
    CHECK(mpu6050_hal_read(0x68u, 0x75u, b, 1u) == 0);
    CHECK(mpu6050_hal_write(0x68u, 0x1Cu, 0u) == 0);
    CHECK(mpu6050_hal_read(0x68u, 0x75u, b, 1u) < 0);
    CHECK(mpu6050_hal_read(0x68u, 0x75u, b, 1u) < 0);
    CHECK(fake_calls() == 4u && fake_log_count() == 4u);
    CHECK((fake_log_get(2u)->flags & FAKE_F_NACK) != 0u);
    fake_fail_after(0xFFFFu);
    CHECK(mpu6050_hal_read(0x68u, 0x75u, b, 1u) == 0);
    fake_nack_all(1u);
    CHECK(mpu6050_hal_read(0x68u, 0x75u, b, 1u) < 0);
    fake_nack_all(0u);
    /* arrivals: 3 samples after each FIFO read, 4 in total */
    fake_reset(0x68u);
    (void)mpu6050_hal_write(0x68u, 0x6Bu, 0x08u);
    (void)mpu6050_hal_write(0x68u, 0x6Au, 0x40u);
    (void)mpu6050_hal_write(0x68u, 0x23u, 0x08u);
    (void)fake_push_samples(2u);
    fake_set_arrivals(3u, 4u);
    (void)mpu6050_hal_read(0x68u, 0x74u, b, 6u);
    CHECK(fake_fifo_bytes() == 24u);                          /* 12 - 6 + 18 */
    (void)mpu6050_hal_read(0x68u, 0x74u, b, 6u);
    CHECK(fake_fifo_bytes() == 24u);                          /* 24 - 6 + 6 (cap: one more) */
    (void)mpu6050_hal_read(0x68u, 0x74u, b, 6u);
    CHECK(fake_fifo_bytes() == 18u);                          /* cap used up */
}

/* ---------------------------------------------------------------- init */

typedef struct { uint8_t rd; uint8_t reg; uint8_t val; uint8_t chk; } step_t;

/* Spec section 3, steps 2-14 in order (a verify = write + read back). chk = 0: value ignored. */
#define N_STEPS 24u
static const step_t STEPS[N_STEPS] = {
    {0u, 0x6Bu, 0x08u, 1u}, {1u, 0x6Bu, 0x08u, 1u},
    {0u, 0x6Cu, 0x07u, 1u}, {1u, 0x6Cu, 0x07u, 1u},
    {0u, 0x6Au, 0x00u, 1u}, {1u, 0x6Au, 0x00u, 1u},
    {0u, 0x23u, 0x00u, 1u}, {1u, 0x23u, 0x00u, 1u},
    {0u, 0x1Au, 0x03u, 1u}, {1u, 0x1Au, 0x03u, 1u},
    {0u, 0x19u, 0x09u, 1u}, {1u, 0x19u, 0x09u, 1u},
    {0u, 0x1Cu, 0x08u, 1u}, {1u, 0x1Cu, 0x08u, 1u},
    {0u, 0x37u, 0x00u, 1u}, {1u, 0x37u, 0x00u, 1u},
    {0u, 0x38u, 0x10u, 1u}, {1u, 0x38u, 0x10u, 1u},
    {0u, 0x6Au, 0x04u, 1u},                              /* FIFO_RESET, no read-back */
    {1u, 0x3Au, 0x00u, 0u},                              /* INT_STATUS, value ignored */
    {0u, 0x23u, 0x08u, 1u}, {1u, 0x23u, 0x08u, 1u},
    {0u, 0x6Au, 0x40u, 1u}, {1u, 0x6Au, 0x40u, 1u}
};

/**
 * Assert log entries [first, first + count) equal STEPS[0 .. count) at address addr.
 *
 * @param first First log index.
 * @param count Number of steps to compare.
 * @param addr Expected address.
 * @return None.
 */
static void expect_steps(uint16_t first, uint8_t count, uint8_t addr)
{
    uint8_t j;
    for (j = 0u; j < count; j++) {
        g_c2 = j;
        if ((uint16_t)(first + j) >= fake_log_count()) { CHECK(0); continue; }
        expect_txn((uint16_t)(first + j), STEPS[j].rd, addr, STEPS[j].reg, 1u);
        if (STEPS[j].chk != 0u) { CHECK(fake_log_get((uint16_t)(first + j))->val == STEPS[j].val); }
    }
}

/**
 * Count the log entries that are writes of 0x40 to PWR_MGMT_1 (0x6B).
 *
 * @return Number of such entries (NACKed ones included).
 */
static uint8_t count_sleep_writes(void)
{
    uint16_t i;
    uint8_t k = 0u;
    for (i = 0u; i < fake_log_count(); i++) {
        const fake_txn_t *t = fake_log_get(i);
        if (t->is_read == 0u && t->reg == 0x6Bu && t->val == 0x40u) { k++; }
    }
    return k;
}

/**
 * Count the log entries that are writes (any register).
 *
 * @return Number of write entries.
 */
static uint8_t count_writes(void)
{
    uint16_t i;
    uint8_t k = 0u;
    for (i = 0u; i < fake_log_count(); i++) {
        if (fake_log_get(i)->is_read == 0u) { k++; }
    }
    return k;
}

/**
 * A successful init at a given address: probe order, the exact register sequence, final state.
 *
 * @param addr 0x68 or 0x69.
 * @return None.
 */
static void t_init_ok(uint8_t addr)
{
    uint8_t p = (addr == 0x69u) ? 2u : 1u;
    g_c1 = addr;
    fake_reset(addr);
    fake_set_int_status(0x10u);                        /* stale overflow flag */
    CHECK(mpu6050_init(&AX_ID) == MPU6050_OK);
    CHECK(mpu6050_address() == addr);
    CHECK(mpu6050_who_am_i() == 0x68u);
    CHECK(fake_log_count() == (uint16_t)(p + N_STEPS));
    expect_txn(0u, 1u, 0x68u, 0x75u, 1u);              /* probe 0x68 first */
    if (addr == 0x69u) {
        CHECK((fake_log_get(0u)->flags & FAKE_F_NACK) != 0u);
        expect_txn(1u, 1u, 0x69u, 0x75u, 1u);          /* then 0x69 */
    } else {
        CHECK((fake_log_get(0u)->flags & FAKE_F_NACK) == 0u);
    }
    expect_steps(p, (uint8_t)N_STEPS, addr);
    CHECK(count_sleep_writes() == 0u);
    CHECK(fake_reg(0x6Bu) == 0x08u);
    CHECK(fake_reg(0x6Cu) == 0x07u);
    CHECK(fake_reg(0x6Au) == 0x40u);
    CHECK(fake_reg(0x23u) == 0x08u);
    CHECK(fake_reg(0x1Au) == 0x03u);
    CHECK(fake_reg(0x19u) == 0x09u);
    CHECK(fake_reg(0x1Cu) == 0x08u);
    CHECK(fake_reg(0x37u) == 0x00u);
    CHECK(fake_reg(0x38u) == 0x10u);
    CHECK(fake_reg(0x3Au) == 0x00u);                   /* stale flag cleared by step 12 */
    CHECK(fake_fifo_active() == 1u);
    CHECK(fake_fifo_bytes() == 0u);
    CHECK(fake_push_samples(2u) == 2u && fake_fifo_bytes() == 12u);
}

/** Probe failures: nobody, wrong WHO_AM_I (clones), earlier success wiped, no write made. */
static void t_init_probe(void)
{
    static const uint8_t whos[] = {0x70u, 0x72u, 0x98u, 0x69u, 0x00u, 0xFFu, 0x67u};
    uint8_t i;
    uint8_t a;
    /* nobody there */
    fake_reset(0u);
    CHECK(mpu6050_init(NULL) == MPU6050_ERR_SENSOR);
    CHECK(fake_log_count() == 2u);
    expect_txn(0u, 1u, 0x68u, 0x75u, 1u);
    expect_txn(1u, 1u, 0x69u, 0x75u, 1u);
    CHECK(count_writes() == 0u);
    CHECK(mpu6050_address() == 0u && mpu6050_who_am_i() == 0u);
    /* bus dead */
    fake_reset(0x68u);
    fake_nack_all(1u);
    CHECK(mpu6050_init(NULL) == MPU6050_ERR_SENSOR);
    CHECK(count_writes() == 0u && mpu6050_address() == 0u && mpu6050_who_am_i() == 0u);
    /* wrong WHO_AM_I at either address */
    for (i = 0u; i < (uint8_t)sizeof whos; i++) {
        for (a = 0u; a < 2u; a++) {
            uint8_t addr = (a == 0u) ? 0x68u : 0x69u;
            g_c1 = whos[i];
            g_c2 = addr;
            fake_reset(addr);
            fake_set_who(whos[i]);
            CHECK(mpu6050_init(&AX_ID) == MPU6050_ERR_SENSOR);
            CHECK(mpu6050_address() == 0u);
            CHECK(mpu6050_who_am_i() == whos[i]);
            CHECK(count_writes() == 0u);
            CHECK(fake_log_count() == 2u);             /* both addresses probed, nothing else */
        }
    }
    /* a good init, then the sensor vanishes: re-init clears address and who */
    fake_reset(0x69u);
    CHECK(mpu6050_init(NULL) == MPU6050_OK && mpu6050_address() == 0x69u);
    fake_reset(0u);
    CHECK(mpu6050_init(NULL) == MPU6050_ERR_SENSOR);
    CHECK(mpu6050_address() == 0u && mpu6050_who_am_i() == 0u);
    /* a good init, then a clone answers */
    fake_reset(0x68u);
    CHECK(mpu6050_init(NULL) == MPU6050_OK);
    fake_set_who(0x70u);
    CHECK(mpu6050_init(NULL) == MPU6050_ERR_SENSOR);
    CHECK(mpu6050_address() == 0u && mpu6050_who_am_i() == 0x70u);
    /* init at 0x69 works from a state where 0x68 once answered */
    fake_reset(0x69u);
    CHECK(mpu6050_init(NULL) == MPU6050_OK && mpu6050_address() == 0x69u);
}

/**
 * Check the aftermath of a failed init (one sleep write as the last call, address 0).
 *
 * @param addr Sensor address used.
 * @param calls_ok Calls that succeeded before the fault (probe included).
 * @return None.
 */
static void expect_init_abort(uint8_t addr, uint16_t calls_ok)
{
    uint16_t last;
    CHECK(mpu6050_address() == 0u);
    CHECK(count_sleep_writes() == 1u);
    last = fake_log_count();
    CHECK(last >= 1u);
    if (last >= 1u) {
        expect_write((uint16_t)(last - 1u), addr, 0x6Bu, 0x40u);   /* the sleep write is the last call */
    }
    CHECK(fake_calls() == (uint16_t)(calls_ok + 2u));              /* ok calls + the failing one + sleep */
}

/** A bus error or a read-back mismatch at every step 2-14 aborts with ERR_BUS and one sleep write. */
static void t_init_faults(void)
{
    uint16_t nn;
    uint8_t j;
    uint8_t a;
    for (a = 0u; a < 2u; a++) {
        uint8_t addr = (a == 0u) ? 0x68u : 0x69u;
        uint8_t p = (a == 0u) ? 1u : 2u;
        for (nn = 0u; nn < N_STEPS; nn++) {
            /* NACK from the call after p + nn successful ones: step table entry nn fails */
            g_c1 = addr;
            g_c2 = nn;
            fake_reset(addr);
            fake_fail_after((uint16_t)(p + nn));
            CHECK(mpu6050_init(&AX_ID) == MPU6050_ERR_BUS);
            expect_init_abort(addr, (uint16_t)(p + nn));
            expect_steps(p, (uint8_t)nn, addr);                    /* everything before it as specified */
        }
        /* mismatch on every read-back (flip bit 0 of the nth read of that register) */
        for (j = 0u; j < N_STEPS; j++) {
            uint8_t seen = 0u;
            uint8_t q;
            if (STEPS[j].rd == 0u || STEPS[j].chk == 0u) { continue; }
            for (q = 0u; q <= j; q++) {
                if (STEPS[q].rd == 1u && STEPS[q].reg == STEPS[j].reg) { seen++; }
            }
            g_c1 = addr;
            g_c2 = j;
            fake_reset(addr);
            fake_corrupt_readback(STEPS[j].reg, seen);
            CHECK(mpu6050_init(NULL) == MPU6050_ERR_BUS);
            CHECK(mpu6050_address() == 0u);
            CHECK(count_sleep_writes() == 1u);
            CHECK(fake_calls() == (uint16_t)(p + j + 1u + 1u));    /* stops at the mismatch, then sleeps */
            expect_steps(p, j, addr);
            expect_txn((uint16_t)(p + j), 1u, addr, STEPS[j].reg, 1u);   /* the corrupted read-back */
            CHECK(fake_reg(0x6Bu) == 0x40u);                       /* really asleep again */
            CHECK(fake_fifo_active() == 0u);
        }
    }
    /* the sleep write is attempted even if it fails too (nothing more after it) */
    fake_reset(0x68u);
    fake_fail_after(3u);
    CHECK(mpu6050_init(NULL) == MPU6050_ERR_BUS);
    CHECK(fake_calls() == 5u && mpu6050_address() == 0u);
    /* a failed init leaves drain unusable; a good init afterwards recovers */
    fake_reset(0x68u);
    fake_fail_after(5u);
    CHECK(mpu6050_init(NULL) == MPU6050_ERR_BUS);
    fake_fail_after(0xFFFFu);
    fake_clear_log();
    {
        cctx_t c;
        cctx_init(&c, 0u, NULL);
        CHECK(drain(&c) == MPU6050_ERR_BUS && fake_calls() == 0u);
        CHECK(mpu6050_init(NULL) == MPU6050_OK && mpu6050_address() == 0x68u);
        CHECK(fake_push_samples(2u) == 2u);
        CHECK(drain(&c) == 2 && c.bad == 0u && c.n == 2u);
    }
}

/** Re-init flushes samples; the axes pointer given to init is used by drain. */
static void t_init_state(void)
{
    cctx_t c;
    ready(0x68u, NULL);
    CHECK(fake_push_samples(9u) == 9u);
    CHECK(mpu6050_init(NULL) == MPU6050_OK);                 /* steps 4+11 flush the FIFO */
    CHECK(fake_fifo_bytes() == 0u);
    cctx_init(&c, fake_next_seq(), NULL);
    (void)fake_push_samples(5u);
    CHECK(drain(&c) == 5 && c.bad == 0u);
    ready(0x69u, &AX_CYC);
    cctx_init(&c, 0u, &AX_CYC);
    (void)fake_push_samples(20u);
    CHECK(drain(&c) == 16 && c.bad == 0u && c.n == 16u);
    CHECK(g_ov == 0u && g_more == false);
    expect_txn(0u, 1u, 0x69u, 0x3Au, 1u);
}

/* ---------------------------------------------------------------- drain */

/** Fresh driver state / failed init: drain does nothing and reports ERR_BUS without any HAL call. */
static void t_guards(void)
{
    cctx_t c;
    cctx_init(&c, 0u, NULL);
    fake_reset(0x68u);
    CHECK(drain(&c) == MPU6050_ERR_BUS);
    CHECK(fake_calls() == 0u && g_ov == 0u && g_more == false && c.n == 0u);
    fake_reset(0u);
    CHECK(mpu6050_init(NULL) == MPU6050_ERR_SENSOR);
    fake_clear_log();
    CHECK(drain(&c) == MPU6050_ERR_BUS);
    CHECK(fake_calls() == 0u && g_ov == 0u && g_more == false);
    CHECK(mpu6050_drain(on_sample, &c, NULL, NULL) == MPU6050_ERR_BUS && fake_calls() == 0u);
}

/** Fill levels around the burst / call limits: counts, order, HAL call sequence, leftovers. */
static void t_drain_levels(void)
{
    static const uint16_t lv[] = {0u, 1u, 2u, 5u, 15u, 16u, 17u, 31u, 32u, 33u, 47u, 48u, 49u, 63u,
                                  64u, 65u, 79u, 80u, 81u, 100u, 150u, 170u};
    uint8_t i;
    for (i = 0u; i < (uint8_t)(sizeof lv / sizeof lv[0]); i++) {
        uint16_t n = lv[i];
        uint16_t del;
        uint8_t bursts;
        uint8_t b;
        bool more;
        uint16_t rem;
        uint16_t sum;
        uint8_t guard;
        uint8_t addr = ((i & 1u) != 0u) ? 0x69u : 0x68u;
        cctx_t c;
        const board_axes_t *ax = ((i % 3u) == 0u) ? &AX_CYC : NULL;
        g_c1 = n;
        ready(addr, ax);
        cctx_init(&c, 0u, ax);
        CHECK(fake_push_samples(n) == n);
        fake_clear_log();
        model_drain(n, &del, &bursts, &more);
        CHECK(drain(&c) == (int16_t)del);
        CHECK(g_ov == 0u);
        CHECK(g_more == more);
        CHECK(c.n == del && c.bad == 0u && c.seq == del);
        CHECK(fake_log_count() == (uint16_t)(2u + 2u * bursts));
        expect_txn(0u, 1u, addr, 0x3Au, 1u);              /* INT_STATUS first */
        expect_txn(1u, 1u, addr, 0x72u, 2u);              /* then FIFO_COUNT, 2-byte burst */
        rem = n;
        for (b = 0u; b < bursts; b++) {
            uint8_t k = (uint8_t)((rem < 16u) ? rem : 16u);
            g_c2 = b;
            expect_txn((uint16_t)(2u + 2u * b), 1u, addr, 0x74u, (uint8_t)(6u * k));
            expect_txn((uint16_t)(3u + 2u * b), 1u, addr, 0x72u, 2u);
            rem = (uint16_t)(rem - k);
        }
        CHECK(fake_fifo_bytes() == (uint16_t)(6u * (n - del)));
        /* keep draining: everything arrives once, in order, never an overrun */
        sum = del;
        for (guard = 0u; guard < 12u; guard++) {
            int16_t r = drain(&c);
            CHECK(r >= 0 && g_ov == 0u);
            sum = (uint16_t)(sum + (uint16_t)r);
            if (r == 0) { break; }
        }
        CHECK(sum == n && c.n == n && c.bad == 0u && fake_fifo_bytes() == 0u);
    }
}

/** A partial sample (count not a multiple of 6) stays in the FIFO for the next drain. */
static void t_drain_partial(void)
{
    cctx_t c;
    uint8_t s[6];
    uint8_t addr = 0x68u;
    ready(addr, NULL);
    cctx_init(&c, 0u, NULL);
    (void)fake_push_samples(3u);
    fake_sample_bytes(3u, s);
    CHECK(fake_push_bytes(s, 4u) == 4u);                   /* 4 bytes of the next sample */
    fake_clear_log();
    CHECK(drain(&c) == 3 && c.bad == 0u && c.n == 3u);
    expect_txn(2u, 1u, addr, 0x74u, 18u);                  /* exactly 3 samples read, not 22 bytes */
    CHECK(fake_fifo_bytes() == 4u);
    CHECK(drain(&c) == 0 && c.n == 3u && fake_fifo_bytes() == 4u);   /* still partial */
    CHECK(g_ov == 0u && g_more == false);
    CHECK(fake_push_bytes(&s[4], 2u) == 2u);
    CHECK(drain(&c) == 1 && c.bad == 0u && c.n == 4u && c.seq == 4u);
    CHECK(fake_fifo_bytes() == 0u);
    /* 5 bytes only: nothing */
    ready(addr, NULL);
    CHECK(fake_push_bytes(s, 5u) == 5u);
    fake_clear_log();
    CHECK(drain(&c) == 0 && fake_log_count() == 2u && fake_fifo_bytes() == 5u);
    CHECK(g_ov == 0u && g_more == false);
}

/** Overflow by INT_STATUS bit 4 and by count >= 1024; the three USER_CTRL writes; clean data after. */
static void t_drain_overflow(void)
{
    cctx_t c;
    uint8_t v;
    uint8_t addr = 0x68u;
    uint8_t s[6];
    for (v = 0u; v < 3u; v++) {
        g_c1 = v;
        ready(addr, NULL);
        cctx_init(&c, 0u, NULL);
        if (v == 0u) {                                    /* real overflow: flag and count 1024 */
            CHECK(fake_push_samples(171u) == 171u);
            CHECK(fake_dropped() == 2u);
        } else if (v == 1u) {                             /* flag only, count < 1024 */
            (void)fake_push_samples(5u);
            fake_set_int_status(0x10u);
        } else {                                          /* count == 1024, flag clear */
            (void)fake_push_samples(170u);
            fake_sample_bytes(170u, s);
            CHECK(fake_push_bytes(s, 4u) == 4u);
            CHECK(fake_dropped() == 0u && fake_reg(0x3Au) == 0u);
        }
        fake_clear_log();
        CHECK(drain(&c) == 0);
        CHECK(g_ov == 1u && g_more == false && c.n == 0u);
        CHECK(fake_log_count() == 5u);
        expect_txn(0u, 1u, addr, 0x3Au, 1u);
        expect_txn(1u, 1u, addr, 0x72u, 2u);
        expect_write(2u, addr, 0x6Au, 0x00u);
        expect_write(3u, addr, 0x6Au, 0x04u);
        expect_write(4u, addr, 0x6Au, 0x40u);
        CHECK(fake_fifo_bytes() == 0u);
        CHECK(fake_reg(0x6Au) == 0x40u && fake_fifo_active() == 1u);
        /* clean aligned data afterwards, no second overrun */
        cctx_init(&c, fake_next_seq(), NULL);
        (void)fake_push_samples(10u);
        CHECK(drain(&c) == 10 && g_ov == 0u && g_more == false && c.bad == 0u && c.n == 10u);
        CHECK(drain(&c) == 0 && g_ov == 0u);
    }
    /* other INT_STATUS bits do not count as overflow */
    ready(addr, NULL);
    cctx_init(&c, 0u, NULL);
    (void)fake_push_samples(3u);
    fake_set_int_status(0xEFu);
    CHECK(drain(&c) == 3 && g_ov == 0u && c.bad == 0u);
    /* 1023 bytes is not an overflow: 170 whole samples, 4 bursts, more */
    ready(addr, NULL);
    cctx_init(&c, 0u, NULL);
    (void)fake_push_samples(170u);
    fake_sample_bytes(170u, s);
    (void)fake_push_bytes(s, 3u);
    CHECK(fake_fifo_bytes() == 1023u);
    CHECK(drain(&c) == 64 && g_ov == 0u && g_more == true && c.bad == 0u);
    /* each of the three reset writes failing gives ERR_BUS, nothing after it */
    for (v = 0u; v < 3u; v++) {
        g_c1 = (uint16_t)(10u + v);
        ready(addr, NULL);
        (void)fake_push_samples(171u);
        fake_clear_log();
        fake_fail_after((uint16_t)(2u + v));
        CHECK(drain(&c) == MPU6050_ERR_BUS);
        CHECK(fake_calls() == (uint16_t)(3u + v));
    }
    /* INT_STATUS bus error / count bus error on the way */
    for (v = 0u; v < 2u; v++) {
        ready(addr, NULL);
        (void)fake_push_samples(171u);
        fake_clear_log();
        fake_fail_after(v);
        CHECK(drain(&c) == MPU6050_ERR_BUS && fake_calls() == (uint16_t)(v + 1u));
    }
}

/** Samples arriving between bursts: re-read rules, count >= 1024 at a re-read, order preserved. */
static void t_drain_reread(void)
{
    cctx_t c;
    uint8_t addr = 0x68u;
    uint8_t s[6];
    uint8_t v;
    /* (a) the FIFO overflows during the drain: stop after the burst, more, next call overruns */
    ready(addr, NULL);
    cctx_init(&c, 0u, NULL);
    (void)fake_push_samples(17u);
    fake_set_arrivals(170u, 170u);
    fake_clear_log();
    CHECK(drain(&c) == 16 && g_more == true && g_ov == 0u && c.bad == 0u && c.n == 16u);
    CHECK(fake_log_count() == 4u);                         /* INT, COUNT, burst, re-read, nothing more */
    expect_txn(2u, 1u, addr, 0x74u, 96u);
    expect_txn(3u, 1u, addr, 0x72u, 2u);
    fake_set_arrivals(0u, 0u);
    CHECK(drain(&c) == 0 && g_ov == 1u && g_more == false);
    CHECK(fake_fifo_bytes() == 0u);
    /* (b) re-read count is exactly 1024 with no flag set */
    ready(addr, NULL);
    cctx_init(&c, 0u, NULL);
    (void)fake_push_samples(16u);
    fake_sample_bytes(16u, s);
    (void)fake_push_bytes(s, 4u);
    fake_set_arrivals(170u, 170u);
    fake_clear_log();
    CHECK(drain(&c) == 16 && g_more == true && g_ov == 0u);
    CHECK(fake_fifo_bytes() == 1024u && fake_dropped() == 0u && fake_log_count() == 4u);
    fake_set_arrivals(0u, 0u);
    fake_clear_log();
    CHECK(drain(&c) == 0 && g_ov == 1u);                   /* the count rule alone catches it */
    CHECK(fake_log_count() == 5u);
    /* (c) steady arrivals of 16 per burst: four bursts, more, in order */
    ready(addr, NULL);
    cctx_init(&c, 0u, NULL);
    (void)fake_push_samples(16u);
    fake_set_arrivals(16u, 1000u);
    fake_clear_log();
    CHECK(drain(&c) == 64 && g_more == true && g_ov == 0u && c.bad == 0u && c.n == 64u);
    CHECK(fake_log_count() == 10u);
    for (v = 0u; v < 4u; v++) {
        expect_txn((uint16_t)(2u + 2u * v), 1u, addr, 0x74u, 96u);
        expect_txn((uint16_t)(3u + 2u * v), 1u, addr, 0x72u, 2u);
    }
    /* (d) a re-read of < 16 whole samples stops the drain: 20 + 5 arriving -> 16, then 9 left */
    ready(addr, NULL);
    cctx_init(&c, 0u, NULL);
    (void)fake_push_samples(20u);
    fake_set_arrivals(5u, 5u);
    fake_clear_log();
    CHECK(drain(&c) == 16 && g_more == false && c.bad == 0u);
    CHECK(fake_log_count() == 4u && fake_fifo_bytes() == 54u);
    fake_set_arrivals(0u, 0u);
    CHECK(drain(&c) == 9 && c.bad == 0u && c.n == 25u);
    /* (e) 16 left after a burst means another burst: 32 pushed, 2 bursts */
    ready(addr, NULL);
    cctx_init(&c, 0u, NULL);
    (void)fake_push_samples(32u);
    fake_clear_log();
    CHECK(drain(&c) == 32 && g_more == false && fake_log_count() == 6u);
}

/**
 * Assert that log entries i .. i + 2 are the FIFO reset: USER_CTRL (0x6A) = 0x00, 0x04, 0x40.
 *
 * @param i Index of the first write.
 * @param addr Expected 7-bit address.
 * @return None.
 */
static void expect_reset(uint16_t i, uint8_t addr)
{
    expect_write(i, addr, 0x6Au, 0x00u);
    expect_write((uint16_t)(i + 1u), addr, 0x6Au, 0x04u);
    expect_write((uint16_t)(i + 2u), addr, 0x6Au, 0x40u);
}

/**
 * After a FIFO reset: the FIFO is empty, ten new samples arrive, and the next drain delivers
 * exactly those ten (whole, in sequence, no garbage), reads INT_STATUS first, and reports no
 * overrun.
 *
 * @return None.
 */
static void expect_fresh(void)
{
    cctx_t c;
    cctx_init(&c, fake_next_seq(), NULL);
    CHECK(fake_fifo_bytes() == 0u);
    (void)fake_push_samples(10u);
    fake_clear_log();
    CHECK(drain(&c) == 10 && g_ov == 0u && g_more == false && c.n == 10u && c.bad == 0u);
    CHECK(fake_log_count() == 4u);
    expect_txn(0u, 1u, 0x68u, 0x3Au, 1u);
    expect_txn(1u, 1u, 0x68u, 0x72u, 2u);
    expect_txn(2u, 1u, 0x68u, 0x74u, 60u);
}

/**
 * Bus errors before, during and after a burst (spec section 4, amended 2026-12-02): an INT_STATUS
 * or FIFO_COUNT read error does no reset; a failed FIFO_R_W burst resets the FIFO with
 * *overrun = 1; if that reset fails too the next call is a reset-only resync call.
 */
static void t_drain_bus(void)
{
    cctx_t c;
    uint8_t kk;
    uint8_t i;
    const fake_txn_t *t;
    /* fail_after(kk): the kk-th call (0 based) and every later one is NACKed */
    static const uint16_t exp_deliv[6]  = {0u, 0u, 0u, 16u, 16u, 32u};   /* delivered by the failed call */
    static const int16_t  exp_retry[6]  = {32, 32, 0, 16, 0, 8};         /* next call, no reset cases */
    static const uint16_t exp_total[6]  = {32u, 32u, 0u, 32u, 0u, 40u};
    /* part 1: the bus stays down for the rest of the failed call */
    for (kk = 0u; kk < 6u; kk++) {
        uint8_t rst = (uint8_t)((kk == 2u || kk == 4u) ? 1u : 0u);   /* failure on a FIFO_R_W burst */
        g_c1 = kk;
        ready(0x68u, NULL);
        cctx_init(&c, 0u, NULL);
        (void)fake_push_samples(40u);
        if (rst) { static const uint8_t tail[2] = {0x12u, 0x34u}; (void)fake_push_bytes(tail, 2u); }
        fake_clear_log();
        fake_fail_after(kk);
        CHECK(drain(&c) == MPU6050_ERR_BUS);
        CHECK(c.n == exp_deliv[kk] && c.bad == 0u);        /* samples before the error stay delivered */
        if (!rst) {
            /* INT_STATUS / FIFO_COUNT / re-read error: no reset, no overrun, nothing else done */
            CHECK(fake_calls() == (uint16_t)(kk + 1u));
            CHECK(g_ov == 0u);
            fake_fail_after(0xFFFFu);
            CHECK(drain(&c) == exp_retry[kk] && g_ov == 0u);   /* a retry delivers the rest, no resync */
            CHECK(c.n == exp_total[kk] && c.bad == 0u);
        } else {
            /* burst error: overrun, the reset's first write is NACKed too (bus down) and ends it */
            CHECK(g_ov == 1u);
            CHECK(fake_calls() == (uint16_t)(kk + 2u));
            CHECK(fake_fifo_bytes() == (uint16_t)(242u - 6u * exp_deliv[kk]));   /* not reset yet */
            /* bus is back: the next call is the resync call, writes only */
            fake_fail_after(0xFFFFu);
            fake_clear_log();
            CHECK(drain(&c) == 0 && g_ov == 1u && g_more == false);
            CHECK(fake_calls() == 3u && fake_log_count() == 3u);   /* no INT_STATUS, no FIFO_COUNT read */
            expect_reset(0u, 0x68u);
            CHECK(c.n == exp_deliv[kk] && c.bad == 0u);
            expect_fresh();                                    /* the call after drains normally */
        }
    }
    /* part 2: a one-call glitch on the burst; the reset itself works */
    for (i = 0u; i < 2u; i++) {
        kk = (uint8_t)(2u + 2u * i);
        g_c1 = kk;
        g_c2 = 2u;
        ready(0x68u, NULL);
        cctx_init(&c, 0u, NULL);
        (void)fake_push_samples(40u);
        { static const uint8_t tail[2] = {0x12u, 0x34u}; (void)fake_push_bytes(tail, 2u); }
        fake_clear_log();
        fake_fail_window(kk, 1u);
        CHECK(drain(&c) == MPU6050_ERR_BUS && g_ov == 1u);
        CHECK(fake_calls() == (uint16_t)(kk + 4u) && fake_log_count() == (uint16_t)(kk + 4u));
        expect_txn(kk, 1u, 0x68u, 0x74u, 96u);
        t = fake_log_get(kk);
        CHECK((t->flags & FAKE_F_NACK) != 0u);
        expect_reset((uint16_t)(kk + 1u), 0x68u);               /* three writes, in order, right after */
        CHECK(c.n == exp_deliv[kk] && c.bad == 0u);             /* earlier bursts stay delivered, in order */
        CHECK(fake_fifo_bytes() == 0u);                         /* misaligned rest and partial tail gone */
        expect_fresh();                                         /* only new samples, none lost or garbled */
    }
    /* part 3: the resync call itself fails (whole reset, then half of it), then retries */
    g_c1 = 3u;
    ready(0x68u, NULL);
    cctx_init(&c, 0u, NULL);
    (void)fake_push_samples(40u);
    fake_clear_log();
    fake_fail_after(2u);                                        /* burst fails, bus down: resync pending */
    CHECK(drain(&c) == MPU6050_ERR_BUS && g_ov == 1u);
    fake_clear_log();
    fake_fail_after(0u);                                        /* still down */
    CHECK(drain(&c) == MPU6050_ERR_BUS && g_ov == 1u && c.n == 0u);
    CHECK(fake_calls() == 1u);                                  /* one reset write, nothing else */
    expect_write(0u, 0x68u, 0x6Au, 0x00u);
    fake_clear_log();
    fake_fail_after(1u);                                        /* 0x00 goes through, 0x04 is NACKed */
    CHECK(drain(&c) == MPU6050_ERR_BUS && g_ov == 1u && c.n == 0u);
    CHECK(fake_calls() == 2u);
    expect_write(0u, 0x68u, 0x6Au, 0x00u);
    expect_write(1u, 0x68u, 0x6Au, 0x04u);
    fake_fail_after(0xFFFFu);
    fake_clear_log();
    CHECK(drain(&c) == 0 && g_ov == 1u && g_more == false);     /* the retry: full reset, writes only */
    CHECK(fake_log_count() == 3u && fake_calls() == 3u);
    expect_reset(0u, 0x68u);
    expect_fresh();
    /* part 4: mpu6050_init clears a pending resync */
    g_c1 = 4u;
    ready(0x68u, NULL);
    cctx_init(&c, 0u, NULL);
    (void)fake_push_samples(40u);
    fake_clear_log();
    fake_fail_after(2u);
    CHECK(drain(&c) == MPU6050_ERR_BUS && g_ov == 1u);
    fake_fail_after(0xFFFFu);
    CHECK(mpu6050_init(NULL) == MPU6050_OK);
    expect_fresh();                                             /* first drain reads INT_STATUS first */
    /* a dead bus after init: no reset, no overrun, the next call is a normal drain */
    g_c1 = 5u;
    ready(0x68u, NULL);
    cctx_init(&c, 0u, NULL);
    fake_nack_all(1u);
    CHECK(drain(&c) == MPU6050_ERR_BUS && g_ov == 0u && fake_calls() == 1u);
    fake_nack_all(0u);
    fake_clear_log();
    CHECK(drain(&c) == 0 && g_ov == 0u && fake_log_count() == 2u);
}

/** NULL overrun / more pointers must be accepted in every path. */
static void t_null_ptrs(void)
{
    cctx_t c;
    uint8_t ov = 0x77u;
    bool more = false;
    ready(0x68u, NULL);
    cctx_init(&c, 0u, NULL);
    (void)fake_push_samples(5u);
    CHECK(mpu6050_drain(on_sample, &c, NULL, NULL) == 5 && c.n == 5u && c.bad == 0u);
    (void)fake_push_samples(100u);
    CHECK(mpu6050_drain(on_sample, &c, &ov, NULL) == 64 && ov == 0u);   /* more would be set */
    (void)fake_push_samples(44u);                                       /* 36 + 44 = 80 queued */
    CHECK(mpu6050_drain(on_sample, &c, NULL, &more) == 64 && more == true && c.bad == 0u);
    ready(0x68u, NULL);
    (void)fake_push_samples(171u);
    CHECK(mpu6050_drain(on_sample, &c, NULL, NULL) == 0 && fake_fifo_bytes() == 0u);
    (void)fake_push_samples(171u);
    CHECK(mpu6050_drain(on_sample, &c, &ov, NULL) == 0 && ov == 1u);
    (void)fake_push_samples(171u);
    more = true;
    CHECK(mpu6050_drain(on_sample, &c, NULL, &more) == 0 && more == false);
}

/* ---------------------------------------------------------------- soak */

static uint32_t g_rng;

/**
 * xorshift32 pseudo-random generator (deterministic, no libc rand).
 *
 * @return Next 32-bit value.
 */
static uint32_t rnd(void)
{
    g_rng ^= g_rng << 13;
    g_rng ^= g_rng >> 17;
    g_rng ^= g_rng << 5;
    return g_rng;
}

/**
 * Random push / drain interleavings against an independent counting model of the FIFO.
 *
 * @param ax Axis table or NULL.
 * @param addr Sensor address.
 * @param seed Random seed (non-zero).
 * @param rounds Number of random operations.
 * @return None.
 */
static void soak(const board_axes_t *ax, uint8_t addr, uint32_t seed, uint16_t rounds)
{
    cctx_t c;
    uint16_t m_n = 0u;          /* whole samples the model says sit in the FIFO */
    uint8_t m_over = 0u;        /* an overflow happened since the last reset */
    uint16_t r;
    g_rng = seed;
    ready(addr, ax);
    cctx_init(&c, 0u, ax);
    for (r = 0u; r < rounds; r++) {
        uint32_t op = rnd() % 10u;
        g_c1 = r;
        if (op < 5u || op == 9u) {
            uint16_t k = (op == 9u) ? (uint16_t)(60u + (rnd() % 140u)) : (uint16_t)(rnd() % 24u);
            (void)fake_push_samples(k);
            if (!m_over) {
                m_n = (uint16_t)(m_n + k);
                if (m_n > 170u) { m_over = 1u; }
            }
        } else {
            uint16_t del;
            uint8_t bursts;
            bool more;
            int16_t ret;
            uint16_t before = c.n;
            ret = drain(&c);
            if (m_over) {
                CHECK(ret == 0 && g_ov == 1u && g_more == false);
                CHECK(fake_fifo_bytes() == 0u && c.n == before);
                m_over = 0u;
                m_n = 0u;
                c.seq = fake_next_seq();                    /* what was queued is gone */
            } else {
                model_drain(m_n, &del, &bursts, &more);
                CHECK(ret == (int16_t)del && g_ov == 0u && g_more == more);
                CHECK((uint16_t)(c.n - before) == del && c.bad == 0u);
                m_n = (uint16_t)(m_n - del);
                CHECK(fake_fifo_bytes() == (uint16_t)(6u * m_n));
                CHECK(c.seq == (uint16_t)(fake_next_seq() - m_n));
            }
        }
    }
    CHECK(c.bad == 0u);
}

/** Soak with several axis tables and addresses. */
static void t_soak(void)
{
    uint16_t rounds;
#ifdef __AVR__
    rounds = 500u;
#else
    rounds = 6000u;
#endif
    soak(NULL, 0x68u, 0x1234567u, rounds);
    soak(&AX_CYC, 0x69u, 0xC0FFEE1u, rounds);
    soak(&AX_ID, 0x68u, 0x2545F491u, rounds);
}

// [AI-GENERATED: Claude Code]  (MPU-3T)
/* ================================================================ MPU-3T: init_imu / drain_imu
 * Written from MODE5_spec.md section 1 (+ MPU_spec.md sections 1, 3, 4) only. Record = 12 bytes
 * (AX AY AZ GX GY GZ, 16-bit big endian), burst <= 8 records (<= 96 B), <= 8 bursts per call. */

#define IMU_REC     12u
#define IMU_BURST    8u
#define IMU_MAXB     8u
#define IMU_CAP     85u      /* whole records that fit below 1024 bytes (85 * 12 = 1020) */

static const board_axes_t AX_NEG    = {{0u, 1u, 2u}, {-1, -1, -1}};
static const board_axes_t AX_SWAP   = {{1u, 2u, 0u}, {1, 1, 1}};
static const board_axes_t AX_BSRC   = {{3u, 255u, 2u}, {1, 1, 1}};
static const board_axes_t AX_BSRCN  = {{7u, 4u, 9u}, {-1, -1, -1}};
static const board_axes_t AX_ODDSG  = {{0u, 1u, 2u}, {0, 2, -2}};
static const board_axes_t AX_ODDSH  = {{0u, 1u, 2u}, {127, -128, 1}};
static const board_axes_t AX_MIXED  = {{2u, 2u, 0u}, {-1, 1, -1}};

/** The axis tables the model-based groups rotate through (NULL = identity). */
static const board_axes_t *const AX_LIST[] = {
    NULL, &AX_ID, &AX_CYC, &AX_NEG, &AX_SWAP, &AX_BSRC, &AX_BSRCN, &AX_ODDSG, &AX_ODDSH, &AX_MIXED
};
#define N_AX ((uint8_t)(sizeof AX_LIST / sizeof AX_LIST[0]))

/**
 * Reference gyro remap (MODE5_spec.md section 1): raw int16 (no shift), src > 2 acts as 0, only sign
 * -1 negates, a negated -32768 is clamped to 32767.
 *
 * @param w Raw gyro words X, Y, Z (sensor frame, unsigned view of the int16).
 * @param ax Axis table or NULL (identity).
 * @param out Remapped gyro values.
 * @return None.
 */
static void model_gyro_axes(const uint16_t w[3], const board_axes_t *ax, int16_t out[3])
{
    uint8_t k;
    for (k = 0u; k < 3u; k++) {
        int32_t s = (ax != NULL) ? (int32_t)ax->src[k] : (int32_t)k;
        int32_t x;
        if (s > 2) { s = 0; }
        x = (w[s] >= 32768u) ? ((int32_t)w[s] - 65536) : (int32_t)w[s];
        if (ax != NULL && ax->sign[k] == -1) { x = -x; }
        if (x > 32767) { x = 32767; }
        out[k] = (int16_t)x;
    }
}

/**
 * Expected delivered accel + gyro of sample number seq after the remap.
 *
 * @param seq Sample sequence number.
 * @param ax Axis table or NULL.
 * @param a Three expected accel values.
 * @param g Three expected gyro values.
 * @return None.
 */
static void model_imu_sample(uint16_t seq, const board_axes_t *ax, int16_t a[3], int16_t g[3])
{
    uint16_t w[3];
    uint8_t k;
    model_sample(seq, ax, a);
    for (k = 0u; k < 3u; k++) { w[k] = fake_gyro_word(seq, k); }
    model_gyro_axes(w, ax, g);
}

/**
 * Closed-form drain schedule over whole 12-byte records, no arrivals (generalises model_drain):
 * n < burst: one burst of n; otherwise floor(n / burst) bursts, at most max_b; more only if the
 * bound cut the drain short (a further full burst was left).
 *
 * @param n Whole records in the FIFO.
 * @param burst Records per burst (16 accel-only, 8 imu).
 * @param max_b Bursts per call (4 accel-only, 8 imu).
 * @param delivered Out: samples delivered.
 * @param bursts Out: bursts made.
 * @param more Out: expected *more.
 * @return None.
 */
static void model_drain_gen(uint16_t n, uint16_t burst, uint8_t max_b, uint16_t *delivered,
                            uint8_t *bursts, bool *more)
{
    *more = false;
    if (n == 0u) {
        *delivered = 0u; *bursts = 0u;
    } else if (n < burst) {
        *delivered = n; *bursts = 1u;
    } else {
        uint16_t b = (uint16_t)(n / burst);
        if (b > max_b) { b = max_b; *more = true; }
        *delivered = (uint16_t)(burst * b);
        *bursts = (uint8_t)b;
    }
}

/**
 * IMU sample callback: compares accel and gyro with the expected next sample, advances the sequence.
 *
 * @param a Remapped accel from the driver.
 * @param g Remapped gyro from the driver.
 * @param ctx Pointer to a cctx_t.
 * @return None.
 */
static void on_imu(const int16_t a[3], const int16_t g[3], void *ctx)
{
    cctx_t *c = (cctx_t *)ctx;
    int16_t ea[3];
    int16_t eg[3];
    model_imu_sample(c->seq, c->ax, ea, eg);
    if (a[0] != ea[0] || a[1] != ea[1] || a[2] != ea[2] ||
        g[0] != eg[0] || g[1] != eg[1] || g[2] != eg[2]) { c->bad++; }
    c->seq++;
    c->n++;
}

/**
 * Call mpu6050_drain_imu with the outputs pre-poisoned (overrun = 0x5A, more = true). Results land
 * in g_ov / g_more.
 *
 * @param c Callback context.
 * @return Return value of mpu6050_drain_imu.
 */
static int16_t drain_imu(cctx_t *c)
{
    g_ov = 0x5Au;
    g_more = true;
    return mpu6050_drain_imu(on_imu, c, &g_ov, &g_more);
}

/**
 * Fresh fake at addr and a successful init_imu, log cleared.
 *
 * @param addr 0x68 or 0x69.
 * @param ax Axis table or NULL.
 * @return None.
 */
static void ready_imu(uint8_t addr, const board_axes_t *ax)
{
    fake_reset(addr);
    CHECK(mpu6050_init_imu(ax) == MPU6050_OK);
    fake_clear_log();
}

/** Spec section 3 as changed by MODE5_spec.md section 1: steps 2-14 plus 8b (GYRO_CONFIG after ACCEL_CONFIG). */
#define N_ISTEPS 26u
static const step_t ISTEPS[N_ISTEPS] = {
    {0u, 0x6Bu, 0x09u, 1u}, {1u, 0x6Bu, 0x09u, 1u},
    {0u, 0x6Cu, 0x00u, 1u}, {1u, 0x6Cu, 0x00u, 1u},
    {0u, 0x6Au, 0x00u, 1u}, {1u, 0x6Au, 0x00u, 1u},
    {0u, 0x23u, 0x00u, 1u}, {1u, 0x23u, 0x00u, 1u},
    {0u, 0x1Au, 0x03u, 1u}, {1u, 0x1Au, 0x03u, 1u},
    {0u, 0x19u, 0x09u, 1u}, {1u, 0x19u, 0x09u, 1u},
    {0u, 0x1Cu, 0x08u, 1u}, {1u, 0x1Cu, 0x08u, 1u},
    {0u, 0x1Bu, 0x10u, 1u}, {1u, 0x1Bu, 0x10u, 1u},      /* step 8b: GYRO_CONFIG, +/-1000 deg/s */
    {0u, 0x37u, 0x00u, 1u}, {1u, 0x37u, 0x00u, 1u},
    {0u, 0x38u, 0x10u, 1u}, {1u, 0x38u, 0x10u, 1u},
    {0u, 0x6Au, 0x04u, 1u},
    {1u, 0x3Au, 0x00u, 0u},
    {0u, 0x23u, 0x78u, 1u}, {1u, 0x23u, 0x78u, 1u},      /* XG, YG, ZG, ACCEL */
    {0u, 0x6Au, 0x40u, 1u}, {1u, 0x6Au, 0x40u, 1u}
};

/**
 * Assert log entries [first, first + count) equal ISTEPS[0 .. count) at address addr.
 *
 * @param first First log index.
 * @param count Number of steps to compare.
 * @param addr Expected address.
 * @return None.
 */
static void expect_isteps(uint16_t first, uint8_t count, uint8_t addr)
{
    uint8_t j;
    for (j = 0u; j < count; j++) {
        g_c2 = j;
        if ((uint16_t)(first + j) >= fake_log_count()) { CHECK(0); continue; }
        expect_txn((uint16_t)(first + j), ISTEPS[j].rd, addr, ISTEPS[j].reg, 1u);
        if (ISTEPS[j].chk != 0u) { CHECK(fake_log_get((uint16_t)(first + j))->val == ISTEPS[j].val); }
    }
}

/** Gyro in the fake itself: GYRO_CONFIG is plain read/write, record layout follows FIFO_EN, -32768 occurs. */
static void t_fake_imu_self(void)
{
    uint8_t b[16];
    uint8_t r[12];
    uint8_t s[6];
    uint16_t i;
    uint16_t hits = 0u;
    fake_reset(0x68u);
    CHECK(mpu6050_hal_read(0x68u, 0x1Bu, b, 1u) == 0 && b[0] == 0u);       /* reset value 0 */
    CHECK(mpu6050_hal_write(0x68u, 0x1Bu, 0x10u) == 0);
    CHECK(mpu6050_hal_read(0x68u, 0x1Bu, b, 1u) == 0 && b[0] == 0x10u);
    CHECK(fake_reg(0x1Bu) == 0x10u);
    for (i = 0u; i < 300u; i++) {
        uint8_t a;
        for (a = 0u; a < 3u; a++) { if (fake_gyro_word(i, a) == 0x8000u) { hits++; } }
    }
    CHECK(hits >= 60u);                                                     /* regular -32768 coverage */
    /* layout: accel only 6 bytes, with gyros 12 bytes, accel words first */
    (void)mpu6050_hal_write(0x68u, 0x6Bu, 0x09u);
    (void)mpu6050_hal_write(0x68u, 0x6Au, 0x40u);
    (void)mpu6050_hal_write(0x68u, 0x23u, 0x08u);
    CHECK(fake_record_bytes(4u, r) == 6u);
    CHECK(fake_push_samples(2u) == 2u && fake_fifo_bytes() == 12u);
    (void)mpu6050_hal_write(0x68u, 0x6Au, 0x00u);
    (void)mpu6050_hal_write(0x68u, 0x6Au, 0x04u);
    (void)mpu6050_hal_write(0x68u, 0x6Au, 0x40u);
    CHECK(fake_fifo_bytes() == 0u);
    (void)mpu6050_hal_write(0x68u, 0x23u, 0x78u);
    CHECK(fake_record_bytes(4u, r) == 12u);
    CHECK(fake_push_samples(3u) == 3u && fake_fifo_bytes() == 36u);
    (void)mpu6050_hal_read(0x68u, 0x72u, b, 2u);
    CHECK(b[0] == 0u && b[1] == 36u);
    (void)mpu6050_hal_read(0x68u, 0x74u, r, 12u);
    fake_sample_bytes(2u, s);                                  /* seq 0, 1 went into the flushed accel FIFO */
    for (i = 0u; i < 6u; i++) { CHECK(r[i] == s[i]); }
    for (i = 0u; i < 3u; i++) {
        CHECK(r[6u + 2u * i] == (uint8_t)(fake_gyro_word(2u, (uint8_t)i) >> 8));
        CHECK(r[7u + 2u * i] == (uint8_t)(fake_gyro_word(2u, (uint8_t)i) & 0xFFu));
    }
    /* gyros only (0x70): 6 bytes of gyro, no accel; accel + one gyro (0x48): 8 bytes */
    (void)mpu6050_hal_write(0x68u, 0x23u, 0x70u);
    CHECK(fake_record_bytes(1u, r) == 6u && fake_fifo_active() == 1u);
    (void)mpu6050_hal_write(0x68u, 0x23u, 0x48u);
    CHECK(fake_record_bytes(1u, r) == 8u);
    (void)mpu6050_hal_write(0x68u, 0x23u, 0x00u);
    CHECK(fake_fifo_active() == 0u && fake_push_samples(1u) == 0u);
    /* overflow with 12-byte records: 86 records = 1032 bytes, 8 dropped */
    (void)mpu6050_hal_write(0x68u, 0x6Au, 0x00u);
    (void)mpu6050_hal_write(0x68u, 0x6Au, 0x04u);
    (void)mpu6050_hal_write(0x68u, 0x6Au, 0x40u);
    (void)mpu6050_hal_write(0x68u, 0x23u, 0x78u);
    (void)mpu6050_hal_read(0x68u, 0x3Au, b, 1u);
    CHECK(fake_push_samples(85u) == 85u && fake_fifo_bytes() == 1020u && fake_dropped() == 0u);
    CHECK(fake_push_samples(1u) == 1u && fake_fifo_bytes() == 1024u && fake_dropped() == 8u);
    (void)mpu6050_hal_read(0x68u, 0x3Au, b, 1u);
    CHECK(b[0] == 0x10u);
}

/**
 * A successful init_imu: probe order, the exact register sequence, final register state.
 *
 * @param addr 0x68 or 0x69.
 * @return None.
 */
static void t_init_imu_ok(uint8_t addr)
{
    uint8_t p = (addr == 0x69u) ? 2u : 1u;
    g_c1 = addr;
    fake_reset(addr);
    fake_set_int_status(0x10u);
    CHECK(mpu6050_init_imu(&AX_ID) == MPU6050_OK);
    CHECK(mpu6050_address() == addr);
    CHECK(mpu6050_who_am_i() == 0x68u);
    CHECK(fake_log_count() == (uint16_t)(p + N_ISTEPS));
    expect_txn(0u, 1u, 0x68u, 0x75u, 1u);
    if (addr == 0x69u) {
        CHECK((fake_log_get(0u)->flags & FAKE_F_NACK) != 0u);
        expect_txn(1u, 1u, 0x69u, 0x75u, 1u);
    }
    expect_isteps(p, (uint8_t)N_ISTEPS, addr);
    CHECK(count_sleep_writes() == 0u);
    CHECK(fake_reg(0x6Bu) == 0x09u);
    CHECK(fake_reg(0x6Cu) == 0x00u);
    CHECK(fake_reg(0x6Au) == 0x40u);
    CHECK(fake_reg(0x23u) == 0x78u);
    CHECK(fake_reg(0x1Au) == 0x03u);
    CHECK(fake_reg(0x19u) == 0x09u);
    CHECK(fake_reg(0x1Cu) == 0x08u);
    CHECK(fake_reg(0x1Bu) == 0x10u);
    CHECK(fake_reg(0x37u) == 0x00u);
    CHECK(fake_reg(0x38u) == 0x10u);
    CHECK(fake_reg(0x3Au) == 0x00u);
    CHECK(fake_fifo_active() == 1u && fake_fifo_bytes() == 0u);
    CHECK(fake_push_samples(2u) == 2u && fake_fifo_bytes() == 24u);        /* 12-byte records */
}

/** Probe failures of init_imu: nobody, bad WHO_AM_I, no write made, address 0. */
static void t_init_imu_probe(void)
{
    static const uint8_t whos[] = {0x70u, 0x72u, 0x98u, 0x69u, 0x00u, 0xFFu};
    uint8_t i;
    uint8_t a;
    fake_reset(0u);
    CHECK(mpu6050_init_imu(NULL) == MPU6050_ERR_SENSOR);
    CHECK(fake_log_count() == 2u && count_writes() == 0u);
    expect_txn(0u, 1u, 0x68u, 0x75u, 1u);
    expect_txn(1u, 1u, 0x69u, 0x75u, 1u);
    CHECK(mpu6050_address() == 0u && mpu6050_who_am_i() == 0u);
    fake_reset(0x68u);
    fake_nack_all(1u);
    CHECK(mpu6050_init_imu(NULL) == MPU6050_ERR_SENSOR);
    CHECK(count_writes() == 0u && mpu6050_address() == 0u);
    for (i = 0u; i < (uint8_t)sizeof whos; i++) {
        for (a = 0u; a < 2u; a++) {
            uint8_t addr = (a == 0u) ? 0x68u : 0x69u;
            g_c1 = whos[i];
            g_c2 = addr;
            fake_reset(addr);
            fake_set_who(whos[i]);
            CHECK(mpu6050_init_imu(&AX_ID) == MPU6050_ERR_SENSOR);
            CHECK(mpu6050_address() == 0u && mpu6050_who_am_i() == whos[i]);
            CHECK(count_writes() == 0u && fake_log_count() == 2u);
        }
    }
    /* success, then the sensor vanishes / a clone answers: address and who are wiped */
    fake_reset(0x69u);
    CHECK(mpu6050_init_imu(NULL) == MPU6050_OK && mpu6050_address() == 0x69u);
    fake_reset(0u);
    CHECK(mpu6050_init_imu(NULL) == MPU6050_ERR_SENSOR);
    CHECK(mpu6050_address() == 0u && mpu6050_who_am_i() == 0u);
    fake_reset(0x68u);
    CHECK(mpu6050_init_imu(NULL) == MPU6050_OK);
    fake_set_who(0x70u);
    CHECK(mpu6050_init_imu(NULL) == MPU6050_ERR_SENSOR);
    CHECK(mpu6050_address() == 0u && mpu6050_who_am_i() == 0x70u);
}

/** NACK or read-back mismatch at every step of init_imu: ERR_BUS, one best-effort sleep write, address 0. */
static void t_init_imu_faults(void)
{
    uint16_t nn;
    uint8_t j;
    uint8_t a;
    for (a = 0u; a < 2u; a++) {
        uint8_t addr = (a == 0u) ? 0x68u : 0x69u;
        uint8_t p = (a == 0u) ? 1u : 2u;
        for (nn = 0u; nn < N_ISTEPS; nn++) {
            g_c1 = addr;
            g_c2 = nn;
            fake_reset(addr);
            fake_fail_after((uint16_t)(p + nn));
            CHECK(mpu6050_init_imu(&AX_ID) == MPU6050_ERR_BUS);
            expect_init_abort(addr, (uint16_t)(p + nn));
            expect_isteps(p, (uint8_t)nn, addr);
        }
        for (j = 0u; j < N_ISTEPS; j++) {
            uint8_t seen = 0u;
            uint8_t q;
            if (ISTEPS[j].rd == 0u || ISTEPS[j].chk == 0u) { continue; }
            for (q = 0u; q <= j; q++) {
                if (ISTEPS[q].rd == 1u && ISTEPS[q].reg == ISTEPS[j].reg) { seen++; }
            }
            g_c1 = addr;
            g_c2 = j;
            fake_reset(addr);
            fake_corrupt_readback(ISTEPS[j].reg, seen);
            CHECK(mpu6050_init_imu(NULL) == MPU6050_ERR_BUS);
            CHECK(mpu6050_address() == 0u);
            CHECK(count_sleep_writes() == 1u);
            CHECK(fake_calls() == (uint16_t)(p + j + 1u + 1u));
            expect_isteps(p, j, addr);
            expect_txn((uint16_t)(p + j), 1u, addr, ISTEPS[j].reg, 1u);
            CHECK(fake_reg(0x6Bu) == 0x40u);
            CHECK(fake_fifo_active() == 0u);
        }
    }
    /* the sleep write is attempted even if it fails too */
    fake_reset(0x68u);
    fake_fail_after(3u);
    CHECK(mpu6050_init_imu(NULL) == MPU6050_ERR_BUS);
    CHECK(fake_calls() == 5u && mpu6050_address() == 0u);
    /* failed init_imu leaves drain_imu unusable (no HAL call); a good one afterwards recovers */
    fake_reset(0x68u);
    fake_fail_after(5u);
    CHECK(mpu6050_init_imu(NULL) == MPU6050_ERR_BUS);
    fake_fail_after(0xFFFFu);
    fake_clear_log();
    {
        cctx_t c;
        cctx_init(&c, 0u, NULL);
        CHECK(drain_imu(&c) == MPU6050_ERR_BUS && fake_calls() == 0u);
        CHECK(mpu6050_init_imu(NULL) == MPU6050_OK && mpu6050_address() == 0x68u);
        CHECK(fake_push_samples(2u) == 2u);
        CHECK(drain_imu(&c) == 2 && c.bad == 0u && c.n == 2u);
    }
}

static int16_t g_lit_a[3];
static int16_t g_lit_g[3];
static uint8_t g_lit_n;

/**
 * Callback that stores the last delivered accel + gyro sample.
 *
 * @param a Accel from the driver.
 * @param g Gyro from the driver.
 * @param ctx Unused.
 * @return None.
 */
static void on_lit(const int16_t a[3], const int16_t g[3], void *ctx)
{
    uint8_t k;
    (void)ctx;
    for (k = 0u; k < 3u; k++) { g_lit_a[k] = a[k]; g_lit_g[k] = g[k]; }
    g_lit_n++;
}

/** Literal accel / gyro expectations (hand computed, independent of the model) for odd axis tables. */
static void t_imu_literal(void)
{
    /* record: accel 0x1230 (291), 0xF000 (-256), 0x8000 (-2048); gyro 0x8000, 0x7FFF, 0x1234 (4660) */
    static const uint8_t rec[12] = {0x12u, 0x30u, 0xF0u, 0x00u, 0x80u, 0x00u,
                                    0x80u, 0x00u, 0x7Fu, 0xFFu, 0x12u, 0x34u};
    static const struct {
        const board_axes_t *ax;
        int16_t a[3];
        int16_t g[3];
    } tc[] = {
        {NULL,       {291, -256, -2048},   {-32768, 32767, 4660}},
        {&AX_ID,     {291, -256, -2048},   {-32768, 32767, 4660}},
        {&AX_NEG,    {-291, 256, 2047},    {32767, -32767, -4660}},      /* -(-32768) clamps to 32767 */
        {&AX_SWAP,   {-256, -2048, 291},   {32767, 4660, -32768}},
        {&AX_CYC,    {256, -2048, -291},   {-32767, 4660, 32767}},
        {&AX_BSRC,   {291, 291, -2048},    {-32768, -32768, 4660}},      /* src > 2 acts as 0 */
        {&AX_BSRCN,  {-291, -291, -291},   {32767, 32767, 32767}},
        {&AX_ODDSG,  {291, -256, -2048},   {-32768, 32767, 4660}},       /* sign other than -1 is +1 */
        {&AX_ODDSH,  {291, -256, -2048},   {-32768, 32767, 4660}},
        {&AX_MIXED,  {2047, -2048, -291},  {-4660, 4660, 32767}}
    };
    uint8_t i;
    uint8_t j;
    for (i = 0u; i < (uint8_t)(sizeof tc / sizeof tc[0]); i++) {
        g_c1 = i;
        ready_imu(0x68u, tc[i].ax);
        CHECK(fake_push_bytes(rec, 12u) == 12u);
        g_lit_n = 0u;
        CHECK(mpu6050_drain_imu(on_lit, NULL, NULL, NULL) == 1);
        CHECK(g_lit_n == 1u);
        for (j = 0u; j < 3u; j++) {
            g_c2 = j;
            CHECK(g_lit_a[j] == tc[i].a[j]);
            CHECK(g_lit_g[j] == tc[i].g[j]);
        }
    }
}

/**
 * Assert that no FIFO_R_W read in the log is longer than 96 bytes or not a multiple of 12, and count them.
 *
 * @param expect_reads Expected number of FIFO_R_W reads, or 0xFF to skip that check.
 * @return None.
 */
static void expect_burst_sizes(uint8_t expect_reads)
{
    uint16_t i;
    uint8_t k = 0u;
    for (i = 0u; i < fake_log_count(); i++) {
        const fake_txn_t *t = fake_log_get(i);
        if (t->is_read != 0u && t->reg == 0x74u && (t->flags & FAKE_F_NACK) == 0u) {
            k++;
            CHECK(t->n <= 96u && (t->n % 12u) == 0u && t->n >= 12u);
        }
    }
    CHECK(k <= IMU_MAXB);
    if (expect_reads != 0xFFu) { CHECK(k == expect_reads); }
}

/** Fill levels of the 12-byte FIFO: counts, order, burst sizes, call sequence, leftovers, more. */
static void t_imu_levels(void)
{
    static const uint16_t lv[] = {0u, 1u, 2u, 5u, 7u, 8u, 9u, 15u, 16u, 17u, 24u, 31u, 40u, 63u, 64u, 65u,
                                  71u, 72u, 73u, 80u, 85u};
    uint8_t i;
    for (i = 0u; i < (uint8_t)(sizeof lv / sizeof lv[0]); i++) {
        uint16_t n = lv[i];
        uint16_t del;
        uint8_t bursts;
        uint8_t b;
        bool more;
        uint16_t rem;
        uint16_t sum;
        uint8_t guard;
        uint8_t addr = ((i & 1u) != 0u) ? 0x69u : 0x68u;
        cctx_t c;
        const board_axes_t *ax = AX_LIST[i % N_AX];
        g_c1 = n;
        ready_imu(addr, ax);
        cctx_init(&c, 0u, ax);
        CHECK(fake_push_samples(n) == n);
        CHECK(fake_fifo_bytes() == (uint16_t)(12u * n));
        fake_clear_log();
        model_drain_gen(n, IMU_BURST, IMU_MAXB, &del, &bursts, &more);
        CHECK(drain_imu(&c) == (int16_t)del);
        CHECK(g_ov == 0u);
        CHECK(g_more == more);
        CHECK(c.n == del && c.bad == 0u && c.seq == del);
        CHECK(fake_log_count() == (uint16_t)(2u + 2u * bursts));
        expect_txn(0u, 1u, addr, 0x3Au, 1u);
        expect_txn(1u, 1u, addr, 0x72u, 2u);
        rem = n;
        for (b = 0u; b < bursts; b++) {
            uint8_t k = (uint8_t)((rem < 8u) ? rem : 8u);
            g_c2 = b;
            expect_txn((uint16_t)(2u + 2u * b), 1u, addr, 0x74u, (uint8_t)(12u * k));
            expect_txn((uint16_t)(3u + 2u * b), 1u, addr, 0x72u, 2u);
            rem = (uint16_t)(rem - k);
        }
        expect_burst_sizes(bursts);
        CHECK(fake_fifo_bytes() == (uint16_t)(12u * (n - del)));
        sum = del;
        for (guard = 0u; guard < 12u; guard++) {
            int16_t r = drain_imu(&c);
            CHECK(r >= 0 && g_ov == 0u);
            sum = (uint16_t)(sum + (uint16_t)r);
            if (r == 0) { break; }
        }
        CHECK(sum == n && c.n == n && c.bad == 0u && fake_fifo_bytes() == 0u);
    }
}

/** A partial record (count not a multiple of 12) stays for the next drain; a 6-byte tail is not a record. */
static void t_imu_partial(void)
{
    static const uint8_t tails[] = {1u, 4u, 6u, 7u, 11u};
    cctx_t c;
    uint8_t r[12];
    uint8_t t;
    uint8_t addr = 0x68u;
    for (t = 0u; t < (uint8_t)sizeof tails; t++) {
        uint8_t tl = tails[t];
        g_c1 = tl;
        ready_imu(addr, NULL);
        cctx_init(&c, 0u, NULL);
        (void)fake_push_samples(3u);
        (void)fake_record_bytes(3u, r);
        CHECK(fake_push_bytes(r, tl) == tl);
        fake_clear_log();
        CHECK(drain_imu(&c) == 3 && c.bad == 0u && c.n == 3u);
        expect_txn(2u, 1u, addr, 0x74u, 36u);              /* exactly 3 records, not 36 + tl bytes */
        CHECK(fake_log_count() == 4u);
        CHECK(fake_fifo_bytes() == tl);
        CHECK(drain_imu(&c) == 0 && c.n == 3u && fake_fifo_bytes() == tl);
        CHECK(g_ov == 0u && g_more == false);
        CHECK(fake_push_bytes(&r[tl], (uint16_t)(12u - tl)) == (uint16_t)(12u - tl));
        CHECK(drain_imu(&c) == 1 && c.bad == 0u && c.n == 4u && c.seq == 4u);
        CHECK(fake_fifo_bytes() == 0u);
    }
    /* only a partial record: nothing, two calls (INT_STATUS, FIFO_COUNT) */
    for (t = 0u; t < (uint8_t)sizeof tails; t++) {
        ready_imu(addr, NULL);
        (void)fake_record_bytes(0u, r);
        CHECK(fake_push_bytes(r, tails[t]) == tails[t]);
        fake_clear_log();
        CHECK(drain_imu(&c) == 0 && fake_log_count() == 2u && fake_fifo_bytes() == tails[t]);
        CHECK(g_ov == 0u && g_more == false);
    }
}

/** Overflow (flag or count >= 1024): reset sequence, overrun = 1, nothing delivered, clean data after. */
static void t_imu_overflow(void)
{
    cctx_t c;
    uint8_t v;
    uint8_t addr = 0x68u;
    uint8_t r[12];
    for (v = 0u; v < 3u; v++) {
        g_c1 = v;
        ready_imu(addr, NULL);
        cctx_init(&c, 0u, NULL);
        if (v == 0u) {                                    /* real overflow: 86 records, flag + count 1024 */
            CHECK(fake_push_samples(86u) == 86u);
            CHECK(fake_dropped() == 8u);
        } else if (v == 1u) {                             /* flag only, count < 1024 */
            (void)fake_push_samples(5u);
            fake_set_int_status(0x10u);
        } else {                                          /* count == 1024, flag clear */
            (void)fake_push_samples(85u);
            (void)fake_record_bytes(85u, r);
            CHECK(fake_push_bytes(r, 4u) == 4u);
            CHECK(fake_dropped() == 0u && fake_reg(0x3Au) == 0u && fake_fifo_bytes() == 1024u);
        }
        fake_clear_log();
        CHECK(drain_imu(&c) == 0);
        CHECK(g_ov == 1u && g_more == false && c.n == 0u);
        CHECK(fake_log_count() == 5u);
        expect_txn(0u, 1u, addr, 0x3Au, 1u);
        expect_txn(1u, 1u, addr, 0x72u, 2u);
        expect_write(2u, addr, 0x6Au, 0x00u);
        expect_write(3u, addr, 0x6Au, 0x04u);
        expect_write(4u, addr, 0x6Au, 0x40u);
        CHECK(fake_fifo_bytes() == 0u);
        CHECK(fake_reg(0x6Au) == 0x40u && fake_fifo_active() == 1u);
        cctx_init(&c, fake_next_seq(), NULL);
        (void)fake_push_samples(6u);
        CHECK(drain_imu(&c) == 6 && g_ov == 0u && g_more == false && c.bad == 0u && c.n == 6u);
        CHECK(drain_imu(&c) == 0 && g_ov == 0u);
    }
    /* other INT_STATUS bits are not an overflow */
    ready_imu(addr, NULL);
    cctx_init(&c, 0u, NULL);
    (void)fake_push_samples(3u);
    fake_set_int_status(0xEFu);
    CHECK(drain_imu(&c) == 3 && g_ov == 0u && c.bad == 0u);
    /* 1023 bytes: 85 whole records + 3 bytes is not an overflow; 64 delivered, more */
    ready_imu(addr, NULL);
    cctx_init(&c, 0u, NULL);
    (void)fake_push_samples(85u);
    (void)fake_record_bytes(85u, r);
    (void)fake_push_bytes(r, 3u);
    CHECK(fake_fifo_bytes() == 1023u);
    CHECK(drain_imu(&c) == 64 && g_ov == 0u && g_more == true && c.bad == 0u);
    /* a failing reset write: ERR_BUS, nothing after it */
    for (v = 0u; v < 3u; v++) {
        g_c1 = (uint16_t)(10u + v);
        ready_imu(addr, NULL);
        (void)fake_push_samples(86u);
        fake_clear_log();
        fake_fail_after((uint16_t)(2u + v));
        CHECK(drain_imu(&c) == MPU6050_ERR_BUS);
        CHECK(fake_calls() == (uint16_t)(3u + v));
    }
    for (v = 0u; v < 2u; v++) {
        ready_imu(addr, NULL);
        (void)fake_push_samples(86u);
        fake_clear_log();
        fake_fail_after(v);
        CHECK(drain_imu(&c) == MPU6050_ERR_BUS && fake_calls() == (uint16_t)(v + 1u));
    }
}

/** Samples arriving between bursts: re-read stops below 8, at most 8 bursts, count >= 1024 at a re-read. */
static void t_imu_reread(void)
{
    cctx_t c;
    uint8_t addr = 0x68u;
    uint8_t r[12];
    uint8_t v;
    /* (a) the FIFO overflows during the drain: stop after the burst, more, the next call overruns */
    ready_imu(addr, NULL);
    cctx_init(&c, 0u, NULL);
    (void)fake_push_samples(9u);
    fake_set_arrivals(100u, 100u);
    fake_clear_log();
    CHECK(drain_imu(&c) == 8 && g_more == true && g_ov == 0u && c.bad == 0u && c.n == 8u);
    CHECK(fake_log_count() == 4u);
    expect_txn(2u, 1u, addr, 0x74u, 96u);
    expect_txn(3u, 1u, addr, 0x72u, 2u);
    fake_set_arrivals(0u, 0u);
    CHECK(drain_imu(&c) == 0 && g_ov == 1u && g_more == false);
    CHECK(fake_fifo_bytes() == 0u);
    /* (b) the re-read count is exactly 1024 (4 bytes + 85 records) with no flag set */
    ready_imu(addr, NULL);
    cctx_init(&c, 0u, NULL);
    (void)fake_push_samples(8u);
    (void)fake_record_bytes(8u, r);
    (void)fake_push_bytes(r, 4u);
    fake_set_arrivals(85u, 85u);
    fake_clear_log();
    CHECK(drain_imu(&c) == 8 && g_more == true && g_ov == 0u);
    CHECK(fake_fifo_bytes() == 1024u && fake_dropped() == 0u && fake_log_count() == 4u);
    fake_set_arrivals(0u, 0u);
    fake_clear_log();
    CHECK(drain_imu(&c) == 0 && g_ov == 1u);
    CHECK(fake_log_count() == 5u);
    /* (c) steady arrivals of 8 per burst: eight bursts, more, in order, 96 B each */
    ready_imu(addr, NULL);
    cctx_init(&c, 0u, NULL);
    (void)fake_push_samples(8u);
    fake_set_arrivals(8u, 1000u);
    fake_clear_log();
    CHECK(drain_imu(&c) == 64 && g_more == true && g_ov == 0u && c.bad == 0u && c.n == 64u);
    CHECK(fake_log_count() == 18u);
    for (v = 0u; v < 8u; v++) {
        expect_txn((uint16_t)(2u + 2u * v), 1u, addr, 0x74u, 96u);
        expect_txn((uint16_t)(3u + 2u * v), 1u, addr, 0x72u, 2u);
    }
    /* (d) steady arrivals of 7 per burst: re-read < 8 stops after the first burst, no more */
    ready_imu(addr, NULL);
    cctx_init(&c, 0u, NULL);
    (void)fake_push_samples(8u);
    fake_set_arrivals(7u, 1000u);
    fake_clear_log();
    CHECK(drain_imu(&c) == 8 && g_more == false && fake_log_count() == 4u && c.bad == 0u);
    CHECK(fake_fifo_bytes() == 84u);
    /* (e) 10 + 5 arriving: 8, then 7 left < 8 so stop; the rest next call */
    ready_imu(addr, NULL);
    cctx_init(&c, 0u, NULL);
    (void)fake_push_samples(10u);
    fake_set_arrivals(5u, 5u);
    fake_clear_log();
    CHECK(drain_imu(&c) == 8 && g_more == false && c.bad == 0u);
    CHECK(fake_log_count() == 4u && fake_fifo_bytes() == 84u);
    fake_set_arrivals(0u, 0u);
    CHECK(drain_imu(&c) == 7 && c.bad == 0u && c.n == 15u);
    /* (f) exactly 8 left after a burst means another burst: 16 pushed, 2 bursts */
    ready_imu(addr, NULL);
    cctx_init(&c, 0u, NULL);
    (void)fake_push_samples(16u);
    fake_clear_log();
    CHECK(drain_imu(&c) == 16 && g_more == false && fake_log_count() == 6u);
    /* (g) the 8-burst bound with the FIFO growing: more is true only because 8 bursts were done */
    ready_imu(addr, NULL);
    cctx_init(&c, 0u, NULL);
    (void)fake_push_samples(72u);
    fake_clear_log();
    CHECK(drain_imu(&c) == 64 && g_more == true && fake_log_count() == 18u && fake_fifo_bytes() == 96u);
    CHECK(drain_imu(&c) == 8 && g_more == false && c.n == 72u && c.bad == 0u);
}

/**
 * After a FIFO reset in imu mode: the FIFO is empty, six new records arrive, and the next drain_imu
 * delivers exactly those six, reads INT_STATUS first, and reports no overrun.
 *
 * @return None.
 */
static void expect_fresh_imu(void)
{
    cctx_t c;
    cctx_init(&c, fake_next_seq(), NULL);
    CHECK(fake_fifo_bytes() == 0u);
    (void)fake_push_samples(6u);
    fake_clear_log();
    CHECK(drain_imu(&c) == 6 && g_ov == 0u && g_more == false && c.n == 6u && c.bad == 0u);
    CHECK(fake_log_count() == 4u);
    expect_txn(0u, 1u, 0x68u, 0x3Au, 1u);
    expect_txn(1u, 1u, 0x68u, 0x72u, 2u);
    expect_txn(2u, 1u, 0x68u, 0x74u, 72u);
}

/** Bus errors and the resync rule (MPU_spec.md section 4, amended 2026-12-02) applied to drain_imu. */
static void t_imu_bus(void)
{
    cctx_t c;
    uint8_t kk;
    uint8_t i;
    static const uint8_t tail[2] = {0x12u, 0x34u};
    /* calls: 0 INT_STATUS, 1 FIFO_COUNT, 2 burst 1, 3 re-read, 4 burst 2, 5 re-read; 40 records queued */
    static const uint16_t exp_deliv[6] = {0u, 0u, 0u, 8u, 8u, 16u};
    for (kk = 0u; kk < 6u; kk++) {
        uint8_t rst = (uint8_t)((kk == 2u || kk == 4u) ? 1u : 0u);
        g_c1 = kk;
        ready_imu(0x68u, NULL);
        cctx_init(&c, 0u, NULL);
        (void)fake_push_samples(40u);
        if (rst) { (void)fake_push_bytes(tail, 2u); }
        fake_clear_log();
        fake_fail_after(kk);
        CHECK(drain_imu(&c) == MPU6050_ERR_BUS);
        CHECK(c.n == exp_deliv[kk] && c.bad == 0u);
        if (!rst) {
            CHECK(fake_calls() == (uint16_t)(kk + 1u));
            CHECK(g_ov == 0u);
            fake_fail_after(0xFFFFu);
            CHECK(drain_imu(&c) == (int16_t)(40u - exp_deliv[kk]) && g_ov == 0u);
            CHECK(c.n == 40u && c.bad == 0u);
        } else {
            CHECK(g_ov == 1u);
            CHECK(fake_calls() == (uint16_t)(kk + 2u));
            CHECK(fake_fifo_bytes() == (uint16_t)(482u - 12u * exp_deliv[kk]));
            fake_fail_after(0xFFFFu);
            fake_clear_log();
            CHECK(drain_imu(&c) == 0 && g_ov == 1u && g_more == false);
            CHECK(fake_calls() == 3u && fake_log_count() == 3u);
            expect_reset(0u, 0x68u);
            CHECK(c.n == exp_deliv[kk] && c.bad == 0u);
            expect_fresh_imu();
        }
    }
    /* a one-call glitch on the burst; the reset itself works */
    for (i = 0u; i < 2u; i++) {
        const fake_txn_t *t;
        kk = (uint8_t)(2u + 2u * i);
        g_c1 = kk;
        ready_imu(0x68u, NULL);
        cctx_init(&c, 0u, NULL);
        (void)fake_push_samples(40u);
        (void)fake_push_bytes(tail, 2u);
        fake_clear_log();
        fake_fail_window(kk, 1u);
        CHECK(drain_imu(&c) == MPU6050_ERR_BUS && g_ov == 1u);
        CHECK(fake_calls() == (uint16_t)(kk + 4u) && fake_log_count() == (uint16_t)(kk + 4u));
        expect_txn(kk, 1u, 0x68u, 0x74u, 96u);
        t = fake_log_get(kk);
        CHECK((t->flags & FAKE_F_NACK) != 0u);
        expect_reset((uint16_t)(kk + 1u), 0x68u);
        CHECK(c.n == exp_deliv[kk] && c.bad == 0u);
        CHECK(fake_fifo_bytes() == 0u);
        expect_fresh_imu();
    }
    /* the resync call itself fails (whole reset, then half of it), then retries */
    ready_imu(0x68u, NULL);
    cctx_init(&c, 0u, NULL);
    (void)fake_push_samples(40u);
    fake_clear_log();
    fake_fail_after(2u);
    CHECK(drain_imu(&c) == MPU6050_ERR_BUS && g_ov == 1u);
    fake_clear_log();
    fake_fail_after(0u);
    CHECK(drain_imu(&c) == MPU6050_ERR_BUS && g_ov == 1u && c.n == 0u);
    CHECK(fake_calls() == 1u);
    expect_write(0u, 0x68u, 0x6Au, 0x00u);
    fake_clear_log();
    fake_fail_after(1u);
    CHECK(drain_imu(&c) == MPU6050_ERR_BUS && g_ov == 1u && c.n == 0u);
    CHECK(fake_calls() == 2u);
    expect_write(0u, 0x68u, 0x6Au, 0x00u);
    expect_write(1u, 0x68u, 0x6Au, 0x04u);
    fake_fail_after(0xFFFFu);
    fake_clear_log();
    CHECK(drain_imu(&c) == 0 && g_ov == 1u && g_more == false);
    CHECK(fake_log_count() == 3u && fake_calls() == 3u);
    expect_reset(0u, 0x68u);
    expect_fresh_imu();
    /* a dead bus after init: no reset, no overrun, the next call is a normal drain */
    ready_imu(0x68u, NULL);
    cctx_init(&c, 0u, NULL);
    fake_nack_all(1u);
    CHECK(drain_imu(&c) == MPU6050_ERR_BUS && g_ov == 0u && fake_calls() == 1u);
    fake_nack_all(0u);
    fake_clear_log();
    CHECK(drain_imu(&c) == 0 && g_ov == 0u && fake_log_count() == 2u);
}

/** init_imu and init both clear a pending resync, whichever mode left it pending. */
static void t_imu_resync_init(void)
{
    cctx_t c;
    cctx_t c2;
    /* pending in imu mode, cleared by init_imu */
    ready_imu(0x68u, NULL);
    cctx_init(&c, 0u, NULL);
    (void)fake_push_samples(40u);
    fake_fail_after(2u);
    CHECK(drain_imu(&c) == MPU6050_ERR_BUS && g_ov == 1u);
    fake_fail_after(0xFFFFu);
    CHECK(mpu6050_init_imu(NULL) == MPU6050_OK);
    expect_fresh_imu();                                  /* INT_STATUS first: no resync call */
    /* pending in imu mode, cleared by init (accel-only) */
    ready_imu(0x68u, NULL);
    (void)fake_push_samples(40u);
    fake_fail_after(2u);
    CHECK(drain_imu(&c) == MPU6050_ERR_BUS && g_ov == 1u);
    fake_fail_after(0xFFFFu);
    CHECK(mpu6050_init(NULL) == MPU6050_OK);
    cctx_init(&c2, fake_next_seq(), NULL);
    (void)fake_push_samples(5u);
    fake_clear_log();
    CHECK(drain(&c2) == 5 && g_ov == 0u && c2.bad == 0u);
    expect_txn(0u, 1u, 0x68u, 0x3Au, 1u);
    /* pending in accel mode, cleared by init_imu */
    ready(0x68u, NULL);
    (void)fake_push_samples(40u);
    fake_fail_after(2u);
    CHECK(drain(&c2) == MPU6050_ERR_BUS && g_ov == 1u);
    fake_fail_after(0xFFFFu);
    CHECK(mpu6050_init_imu(NULL) == MPU6050_OK);
    expect_fresh_imu();
    /* a wrong-mode call does not consume the pending resync */
    ready_imu(0x68u, NULL);
    cctx_init(&c, 0u, NULL);
    (void)fake_push_samples(40u);
    fake_fail_after(2u);
    CHECK(drain_imu(&c) == MPU6050_ERR_BUS);
    fake_fail_after(0xFFFFu);
    fake_clear_log();
    CHECK(drain(&c2) == MPU6050_ERR_BUS && fake_calls() == 0u);
    CHECK(drain_imu(&c) == 0 && g_ov == 1u && fake_log_count() == 3u);   /* the resync call still happens */
    expect_fresh_imu();
}

/** Mode guard: wrong drain, no init, failed init, and switching modes by re-init in both directions. */
static void t_imu_mode_guard(void)
{
    cctx_t c;
    cctx_t ci;
    uint8_t round;
    /* no successful init (the driver state outlives fake_reset, so make the last init fail) */
    cctx_init(&ci, 0u, NULL);
    fake_reset(0u);
    CHECK(mpu6050_init_imu(NULL) == MPU6050_ERR_SENSOR);
    fake_clear_log();
    CHECK(drain_imu(&ci) == MPU6050_ERR_BUS);
    CHECK(fake_calls() == 0u && g_ov == 0u && g_more == false && ci.n == 0u);
    CHECK(mpu6050_drain_imu(on_imu, &ci, NULL, NULL) == MPU6050_ERR_BUS && fake_calls() == 0u);
    /* init_imu then drain (accel): refused, FIFO untouched */
    ready_imu(0x68u, NULL);
    cctx_init(&c, 0u, NULL);
    (void)fake_push_samples(5u);
    fake_clear_log();
    CHECK(drain(&c) == MPU6050_ERR_BUS);
    CHECK(fake_calls() == 0u && g_ov == 0u && g_more == false && c.n == 0u);
    CHECK(mpu6050_drain(on_sample, &c, NULL, NULL) == MPU6050_ERR_BUS && fake_calls() == 0u);
    CHECK(fake_fifo_bytes() == 60u);
    cctx_init(&ci, 0u, NULL);
    CHECK(drain_imu(&ci) == 5 && ci.bad == 0u && ci.n == 5u);       /* the right drain still works */
    /* init then drain_imu: refused, FIFO untouched */
    ready(0x68u, NULL);
    cctx_init(&c, 0u, NULL);
    (void)fake_push_samples(5u);
    fake_clear_log();
    CHECK(drain_imu(&ci) == MPU6050_ERR_BUS);
    CHECK(fake_calls() == 0u && g_ov == 0u && g_more == false);
    CHECK(mpu6050_drain_imu(on_imu, &ci, NULL, NULL) == MPU6050_ERR_BUS && fake_calls() == 0u);
    CHECK(fake_fifo_bytes() == 30u);
    CHECK(drain(&c) == 5 && c.bad == 0u && c.n == 5u);
    /* a failed init_imu (sensor gone / bus fault) leaves both drains refused */
    ready_imu(0x68u, NULL);
    fake_reset(0u);
    CHECK(mpu6050_init_imu(NULL) == MPU6050_ERR_SENSOR);
    fake_clear_log();
    CHECK(drain_imu(&ci) == MPU6050_ERR_BUS && drain(&c) == MPU6050_ERR_BUS && fake_calls() == 0u);
    ready_imu(0x68u, NULL);
    fake_fail_after(7u);
    CHECK(mpu6050_init_imu(NULL) == MPU6050_ERR_BUS);
    fake_fail_after(0xFFFFu);
    fake_clear_log();
    CHECK(drain_imu(&ci) == MPU6050_ERR_BUS && drain(&c) == MPU6050_ERR_BUS && fake_calls() == 0u);
    /* a failed init after a good init_imu: still refused in both modes */
    ready_imu(0x68u, NULL);
    fake_set_who(0x70u);
    CHECK(mpu6050_init(NULL) == MPU6050_ERR_SENSOR);
    fake_set_who(0x68u);
    fake_clear_log();
    CHECK(drain_imu(&ci) == MPU6050_ERR_BUS && drain(&c) == MPU6050_ERR_BUS && fake_calls() == 0u);
    /* switching by re-init, both ways, repeatedly, with data queued in the old format */
    ready(0x69u, &AX_CYC);
    for (round = 0u; round < 4u; round++) {
        g_c1 = round;
        (void)fake_push_samples(9u);
        CHECK(mpu6050_init_imu(&AX_NEG) == MPU6050_OK);      /* the old 6-byte records are flushed */
        CHECK(fake_fifo_bytes() == 0u && fake_reg(0x23u) == 0x78u && fake_reg(0x6Bu) == 0x09u);
        cctx_init(&ci, fake_next_seq(), &AX_NEG);
        (void)fake_push_samples(11u);
        CHECK(fake_fifo_bytes() == 132u);
        fake_clear_log();
        CHECK(drain(&c) == MPU6050_ERR_BUS && fake_calls() == 0u);
        CHECK(drain_imu(&ci) == 8 && ci.bad == 0u && g_more == false);
        CHECK(drain_imu(&ci) == 3 && ci.n == 11u);            /* 3 left (< 8) after the first drain */
        (void)fake_push_samples(1u);
        CHECK(drain_imu(&ci) == 1 && ci.bad == 0u && ci.n == 12u);
        (void)fake_push_samples(7u);
        CHECK(mpu6050_init(&AX_CYC) == MPU6050_OK);           /* the 12-byte records are flushed */
        CHECK(fake_fifo_bytes() == 0u && fake_reg(0x23u) == 0x08u && fake_reg(0x6Bu) == 0x08u);
        CHECK(fake_reg(0x6Cu) == 0x07u);
        cctx_init(&c, fake_next_seq(), &AX_CYC);
        (void)fake_push_samples(11u);
        CHECK(fake_fifo_bytes() == 66u);
        fake_clear_log();
        CHECK(drain_imu(&ci) == MPU6050_ERR_BUS && fake_calls() == 0u);
        CHECK(drain(&c) == 11 && c.bad == 0u && c.n == 11u);
    }
}

/** NULL overrun / more pointers are accepted on every drain_imu path. */
static void t_imu_null_ptrs(void)
{
    cctx_t c;
    uint8_t ov = 0x77u;
    bool more = false;
    ready_imu(0x68u, NULL);
    cctx_init(&c, 0u, NULL);
    (void)fake_push_samples(5u);
    CHECK(mpu6050_drain_imu(on_imu, &c, NULL, NULL) == 5 && c.n == 5u && c.bad == 0u);
    (void)fake_push_samples(80u);
    CHECK(mpu6050_drain_imu(on_imu, &c, &ov, NULL) == 64 && ov == 0u);
    CHECK(mpu6050_drain_imu(on_imu, &c, NULL, &more) == 16 && more == false && c.bad == 0u);
    (void)fake_push_samples(86u);
    CHECK(mpu6050_drain_imu(on_imu, &c, NULL, NULL) == 0 && fake_fifo_bytes() == 0u);
    (void)fake_push_samples(86u);
    CHECK(mpu6050_drain_imu(on_imu, &c, &ov, NULL) == 0 && ov == 1u);
    (void)fake_push_samples(86u);
    more = true;
    CHECK(mpu6050_drain_imu(on_imu, &c, NULL, &more) == 0 && more == false);
    mpu6050_init(NULL);
    CHECK(mpu6050_drain_imu(on_imu, &c, NULL, NULL) == MPU6050_ERR_BUS);
}

/**
 * Mixed soak: random pushes, drains in the right and the wrong mode, re-init in either mode and
 * bus faults (bus down for the rest of a call, or a one-call glitch), against a counting model of
 * the FIFO. Faults are only injected while no overflow is pending, so the model stays exact.
 *
 * @param seed Random seed (non-zero).
 * @param rounds Number of random operations.
 * @return None.
 */
static void soak_mixed(uint32_t seed, uint16_t rounds)
{
    cctx_t c;
    const board_axes_t *ax = &AX_CYC;
    uint8_t addr = 0x68u;
    uint8_t imu = 1u;           /* current driver mode */
    uint16_t rec = 12u;         /* bytes per record in this mode */
    uint16_t cap = 85u;         /* records that fit below 1024 bytes */
    uint16_t m_n = 0u;          /* whole records in the FIFO per the model */
    uint8_t m_over = 0u;        /* overflow since the last reset */
    uint8_t m_resync = 0u;      /* a failed burst could not reset the FIFO */
    uint16_t r;
    g_rng = seed;
    fake_reset(addr);
    CHECK(mpu6050_init_imu(ax) == MPU6050_OK);
    cctx_init(&c, 0u, ax);
    for (r = 0u; r < rounds; r++) {
        uint32_t op = rnd() % 16u;
        g_c1 = r;
        if (op < 5u) {                                   /* small push */
            uint16_t k = (uint16_t)(rnd() % 24u);
            (void)fake_push_samples(k);
            if (!m_over) { m_n = (uint16_t)(m_n + k); if (m_n > cap) { m_over = 1u; } }
        } else if (op == 5u) {                           /* big push */
            uint16_t k = (uint16_t)(30u + (rnd() % 120u));
            (void)fake_push_samples(k);
            if (!m_over) { m_n = (uint16_t)(m_n + k); if (m_n > cap) { m_over = 1u; } }
        } else if (op == 6u) {                           /* re-init, random mode and table */
            imu = (uint8_t)(rnd() & 1u);
            ax = AX_LIST[rnd() % N_AX];
            fake_clear_log();
            CHECK((imu ? mpu6050_init_imu(ax) : mpu6050_init(ax)) == MPU6050_OK);
            rec = imu ? 12u : 6u;
            cap = imu ? 85u : 170u;
            m_n = 0u; m_over = 0u; m_resync = 0u;
            CHECK(fake_fifo_bytes() == 0u);
            cctx_init(&c, fake_next_seq(), ax);
        } else if (op == 7u) {                           /* wrong-mode drain: refused, nothing touched */
            uint16_t before = fake_fifo_bytes();
            cctx_t w;
            cctx_init(&w, 0u, ax);
            fake_clear_log();
            CHECK((imu ? drain(&w) : drain_imu(&w)) == MPU6050_ERR_BUS);
            CHECK(fake_calls() == 0u && g_ov == 0u && g_more == false && w.n == 0u);
            CHECK(fake_fifo_bytes() == before);
        } else {                                         /* drain, op 8..9 clean, 10..15 with a fault */
            uint16_t del;
            uint8_t bursts;
            bool more;
            int16_t ret;
            uint16_t before = c.n;
            uint8_t fault = (uint8_t)((op >= 10u && !m_over && !m_resync && m_n != 0u) ? 1u : 0u);
            uint8_t bus_down = (uint8_t)(rnd() & 1u);
            uint16_t pos = (uint16_t)(rnd() % 12u);
            fake_clear_log();
            if (fault) {
                if (bus_down) { fake_fail_after(pos); } else { fake_fail_window(pos, 1u); }
            }
            ret = imu ? drain_imu(&c) : drain(&c);
            fake_fail_after(0xFFFFu);
            if (m_resync) {
                CHECK(ret == 0 && g_ov == 1u && g_more == false && c.n == before);
                CHECK(fake_calls() == 3u && count_writes() == 3u);
                CHECK(fake_fifo_bytes() == 0u);
                /* the resync call does not read INT_STATUS: a pending overflow flag survives it, so
                 * m_over stays and the next normal drain reports it (with an empty FIFO) */
                m_resync = 0u; m_n = 0u;
                c.seq = fake_next_seq();
            } else if (m_over) {
                CHECK(ret == 0 && g_ov == 1u && g_more == false && c.n == before);
                CHECK(fake_fifo_bytes() == 0u);
                m_over = 0u; m_n = 0u;
                c.seq = fake_next_seq();
            } else if (ret >= 0) {
                model_drain_gen(m_n, imu ? 8u : 16u, imu ? 8u : 4u, &del, &bursts, &more);
                if (!fault) {
                    CHECK(ret == (int16_t)del && g_more == more);
                    CHECK((uint16_t)(c.n - before) == del);
                } else {                                  /* the fault fell after the last call: normal */
                    CHECK(ret == (int16_t)del && (uint16_t)(c.n - before) == del);
                }
                CHECK(g_ov == 0u && c.bad == 0u);
                m_n = (uint16_t)(m_n - del);
                CHECK(fake_fifo_bytes() == (uint16_t)(rec * m_n));
                CHECK(c.seq == (uint16_t)(fake_next_seq() - m_n));
            } else {
                uint16_t got = (uint16_t)(c.n - before);
                CHECK(fault && ret == MPU6050_ERR_BUS && c.bad == 0u);
                CHECK(got <= m_n && got <= 64u);
                if (g_ov == 0u) {                         /* INT_STATUS / COUNT / re-read failed: no reset */
                    m_n = (uint16_t)(m_n - got);
                    CHECK(fake_fifo_bytes() == (uint16_t)(rec * m_n));
                } else if (fake_fifo_bytes() == 0u) {     /* burst failed, FIFO reset went through */
                    m_n = 0u;
                    c.seq = fake_next_seq();
                } else {                                  /* burst failed and the bus was down: resync due */
                    CHECK(fake_fifo_bytes() == (uint16_t)(rec * (m_n - got)));
                    m_n = (uint16_t)(m_n - got);
                    m_resync = 1u;
                }
                CHECK(got % (imu ? 8u : 16u) == 0u || g_ov == 0u);
                if (g_ov == 0u) { c.seq = (uint16_t)(fake_next_seq() - m_n); }
            }
        }
    }
    CHECK(c.bad == 0u);
}

/** Mixed soak with several seeds. */
static void t_imu_soak(void)
{
    uint16_t rounds;
#ifdef __AVR__
    rounds = 400u;
#else
    rounds = 8000u;
#endif
    soak_mixed(0x1234567u, rounds);
    soak_mixed(0xC0FFEE1u, rounds);
    soak_mixed(0x2545F491u, rounds);
    soak_mixed(0x9E3779B9u, rounds);
}

// [END AI-GENERATED]

/* ---------------------------------------------------------------- main */

/**
 * Run every group; exit 0 only if no check failed.
 *
 * @return 0 on the host when all pass (on sim16 sim16_exit stops the CPU).
 */
int main(void)
{
    sim16_init();
    printf("sizeof(int)=%u\n", (unsigned)sizeof(int));
    group_begin("pre-init guards"); t_guards(); group_end();
    group_begin("unpack values"); t_unpack_values(); group_end();
    group_begin("unpack axes"); t_unpack_axes(); group_end();
    group_begin("fake self-check"); t_fake_self(); group_end();
    group_begin("init@0x68"); t_init_ok(0x68u); group_end();
    group_begin("init@0x69"); t_init_ok(0x69u); group_end();
    group_begin("init probe"); t_init_probe(); group_end();
    group_begin("init faults"); t_init_faults(); group_end();
    group_begin("init state"); t_init_state(); group_end();
    group_begin("drain levels"); t_drain_levels(); group_end();
    group_begin("drain partial"); t_drain_partial(); group_end();
    group_begin("drain overflow"); t_drain_overflow(); group_end();
    group_begin("drain re-read"); t_drain_reread(); group_end();
    group_begin("drain bus errors"); t_drain_bus(); group_end();
    group_begin("NULL pointers"); t_null_ptrs(); group_end();
    group_begin("soak"); t_soak(); group_end();
    /* MPU-3T: init_imu / drain_imu (MODE5_spec.md section 1) */
    group_begin("fake gyro self-check"); t_fake_imu_self(); group_end();
    group_begin("init_imu@0x68"); t_init_imu_ok(0x68u); group_end();
    group_begin("init_imu@0x69"); t_init_imu_ok(0x69u); group_end();
    group_begin("init_imu probe"); t_init_imu_probe(); group_end();
    group_begin("init_imu faults"); t_init_imu_faults(); group_end();
    group_begin("imu literal values"); t_imu_literal(); group_end();
    group_begin("drain_imu levels"); t_imu_levels(); group_end();
    group_begin("drain_imu partial"); t_imu_partial(); group_end();
    group_begin("drain_imu overflow"); t_imu_overflow(); group_end();
    group_begin("drain_imu re-read"); t_imu_reread(); group_end();
    group_begin("drain_imu bus errors"); t_imu_bus(); group_end();
    group_begin("imu resync vs init"); t_imu_resync_init(); group_end();
    group_begin("imu mode guard"); t_imu_mode_guard(); group_end();
    group_begin("drain_imu NULL pointers"); t_imu_null_ptrs(); group_end();
    group_begin("imu soak"); t_imu_soak(); group_end();
    if (g_fails != 0u) {
        printf("mpu6050 tests: %u of %lu checks FAILED\n", (unsigned)g_fails, (unsigned long)g_checks);
    } else {
        printf("mpu6050 tests: all groups passed (%lu checks)\n", (unsigned long)g_checks);
    }
    sim16_exit((int16_t)((g_fails != 0u) ? 1 : 0));
    return (g_fails != 0u) ? 1 : 0;
}
// [END AI-GENERATED]
