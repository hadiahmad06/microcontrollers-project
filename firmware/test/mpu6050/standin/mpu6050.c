// [AI-GENERATED: Claude Code]
/* STAND-IN (harness proof only): a minimal driver written from MPU_spec.md sections 1, 3, 4. */
#include <stddef.h>
#include "mpu6050.h"
#include "mpu6050_hal.h"

static uint8_t s_addr;
static uint8_t s_who;
static const board_axes_t *s_axes;
static uint8_t s_imu;   /* 1 after a successful init_imu, 0 after init */
static bool s_resync;   /* a FIFO reset after a failed burst did not go through (spec section 4) */

/**
 * Write a register then read it back.
 *
 * @param reg Register.
 * @param val Value.
 * @return 0 if written and read back equal, else -1.
 */
static int8_t verify(uint8_t reg, uint8_t val)
{
    uint8_t b = 0u;
    if (mpu6050_hal_write(s_addr, reg, val) < 0) { return -1; }
    if (mpu6050_hal_read(s_addr, reg, &b, 1u) < 0) { return -1; }
    return (b == val) ? 0 : -1;
}

/**
 * FIFO reset: USER_CTRL = 0x00, 0x04, 0x40, no read-back, stop at the first failing write.
 *
 * @return 0, or -1 on a bus error.
 */
static int8_t fifo_reset(void)
{
    if (mpu6050_hal_write(s_addr, 0x6Au, 0x00u) < 0) { return -1; }
    if (mpu6050_hal_write(s_addr, 0x6Au, 0x04u) < 0) { return -1; }
    if (mpu6050_hal_write(s_addr, 0x6Au, 0x40u) < 0) { return -1; }
    return 0;
}

/**
 * Read FIFO_COUNT (two bytes, H then L).
 *
 * @param count Out: bytes in the FIFO.
 * @return 0 or -1.
 */
static int8_t read_count(uint16_t *count)
{
    uint8_t b[2];
    if (mpu6050_hal_read(s_addr, 0x72u, b, 2u) < 0) { return -1; }
    *count = (uint16_t)(((uint16_t)b[0] << 8) | b[1]);
    return 0;
}

/**
 * Probe and configure; shared by init and init_imu (spec section 3 / MODE5_spec.md section 1).
 *
 * @param axes Axis table or NULL.
 * @param imu 1 for the accel + gyro configuration.
 * @return MPU6050_OK, MPU6050_ERR_SENSOR or MPU6050_ERR_BUS.
 */
static int8_t init_core(const board_axes_t *axes, uint8_t imu)
{
    static const uint8_t cfg_a[][2] = {
        {0x6Bu, 0x08u}, {0x6Cu, 0x07u}, {0x6Au, 0x00u}, {0x23u, 0x00u}, {0x1Au, 0x03u},
        {0x19u, 0x09u}, {0x1Cu, 0x08u}, {0x37u, 0x00u}, {0x38u, 0x10u}
    };
    static const uint8_t cfg_i[][2] = {
        {0x6Bu, 0x09u}, {0x6Cu, 0x00u}, {0x6Au, 0x00u}, {0x23u, 0x00u}, {0x1Au, 0x03u},
        {0x19u, 0x09u}, {0x1Cu, 0x08u}, {0x1Bu, 0x10u}, {0x37u, 0x00u}, {0x38u, 0x10u}
    };
    static const uint8_t cand[2] = {0x68u, 0x69u};
    uint8_t i;
    uint8_t n = imu ? 10u : 9u;
    uint8_t b = 0u;
    s_axes = axes;
    s_addr = 0u;
    s_who = 0u;
    s_imu = 0u;
    s_resync = false;
    for (i = 0u; i < 2u; i++) {
        if (mpu6050_hal_read(cand[i], 0x75u, &b, 1u) < 0) { continue; }
        s_who = b;
        if (b == 0x68u) { s_addr = cand[i]; break; }
    }
    if (s_addr == 0u) { return MPU6050_ERR_SENSOR; }
    for (i = 0u; i < n; i++) {
        const uint8_t *e = imu ? cfg_i[i] : cfg_a[i];
        if (verify(e[0], e[1]) < 0) { goto fail; }
    }
    if (mpu6050_hal_write(s_addr, 0x6Au, 0x04u) < 0) { goto fail; }
    if (mpu6050_hal_read(s_addr, 0x3Au, &b, 1u) < 0) { goto fail; }
    if (verify(0x23u, imu ? 0x78u : 0x08u) < 0) { goto fail; }
    if (verify(0x6Au, 0x40u) < 0) { goto fail; }
    s_imu = imu;
    return MPU6050_OK;
fail:
    (void)mpu6050_hal_write(s_addr, 0x6Bu, 0x40u);
    s_addr = 0u;
    return MPU6050_ERR_BUS;
}

int8_t mpu6050_init(const board_axes_t *axes) { return init_core(axes, 0u); }
int8_t mpu6050_init_imu(const board_axes_t *axes) { return init_core(axes, 1u); }

uint8_t mpu6050_address(void) { return s_addr; }
uint8_t mpu6050_who_am_i(void) { return s_who; }

void mpu6050_unpack(const uint8_t raw[6], const board_axes_t *axes, int16_t out[3])
{
    int16_t v[3];
    uint8_t k;
    for (k = 0u; k < 3u; k++) {
        int16_t r = (int16_t)(uint16_t)(((uint16_t)raw[2u * k] << 8) | raw[2u * k + 1u]);
        v[k] = (int16_t)(r >> 4);
    }
    for (k = 0u; k < 3u; k++) {
        uint8_t src = (axes != NULL) ? axes->src[k] : k;
        int32_t x;
        if (src > 2u) { src = 0u; }
        x = v[src];
        if (axes != NULL && axes->sign[k] == -1) { x = -x; }
        if (x > 2047) { x = 2047; }
        out[k] = (int16_t)x;
    }
}

/**
 * Drain core for both modes (spec section 4; MODE5_spec.md section 1 for the imu numbers).
 *
 * @param imu 1 = 12-byte records, 8 per burst, 8 bursts; 0 = 6-byte records, 16 per burst, 4 bursts.
 * @param cb Accel-only callback (imu = 0).
 * @param icb Accel + gyro callback (imu = 1).
 * @param ctx Callback context.
 * @param overrun Out, may be NULL.
 * @param more Out, may be NULL.
 * @return Samples delivered or MPU6050_ERR_BUS.
 */
static int16_t drain_core(uint8_t imu, mpu6050_sample_cb cb, mpu6050_imu_cb icb, void *ctx,
                          uint8_t *overrun, bool *more)
{
    uint8_t buf[96];
    const uint16_t rec = imu ? 12u : 6u;
    const uint16_t per = imu ? 8u : 16u;
    const uint8_t maxb = imu ? 8u : 4u;
    uint8_t st = 0u;
    uint16_t count = 0u;
    uint16_t n;
    int16_t total = 0;
    uint8_t bursts = 0u;
    bool first = true;
    if (overrun != NULL) { *overrun = 0u; }
    if (more != NULL) { *more = false; }
    if (s_addr == 0u || s_imu != imu) { return MPU6050_ERR_BUS; }
    if (s_resync) {
        if (overrun != NULL) { *overrun = 1u; }
        if (fifo_reset() < 0) { return MPU6050_ERR_BUS; }
        s_resync = false;
        return 0;
    }
    if (mpu6050_hal_read(s_addr, 0x3Au, &st, 1u) < 0) { return MPU6050_ERR_BUS; }
    if (read_count(&count) < 0) { return MPU6050_ERR_BUS; }
    if ((st & 0x10u) != 0u || count >= 1024u) {
        if (overrun != NULL) { *overrun = 1u; }
        if (fifo_reset() < 0) { return MPU6050_ERR_BUS; }
        return 0;
    }
    n = (uint16_t)(count / rec);
    for (;;) {
        uint8_t k;
        uint8_t j;
        if (first) { if (n == 0u) { break; } } else { if (n < per) { break; } }
        if (bursts == maxb) { if (more != NULL) { *more = true; } break; }
        k = (uint8_t)((n < per) ? n : per);
        if (mpu6050_hal_read(s_addr, 0x74u, buf, (uint8_t)(rec * k)) < 0) {
            if (overrun != NULL) { *overrun = 1u; }
            if (fifo_reset() < 0) { s_resync = true; }
            return MPU6050_ERR_BUS;
        }
        for (j = 0u; j < k; j++) {
            int16_t s[3];
            const uint8_t *r = &buf[rec * j];
            mpu6050_unpack(r, s_axes, s);
            if (imu) {
                int16_t g[3];
                uint8_t q;
                for (q = 0u; q < 3u; q++) {
                    uint8_t src = (s_axes != NULL) ? s_axes->src[q] : q;
                    int32_t x;
                    if (src > 2u) { src = 0u; }
                    x = (int16_t)(uint16_t)(((uint16_t)r[6u + 2u * src] << 8) | r[7u + 2u * src]);
                    if (s_axes != NULL && s_axes->sign[q] == -1) { x = -x; }
                    if (x > 32767) { x = 32767; }
                    g[q] = (int16_t)x;
                }
                icb(s, g, ctx);
            } else {
                cb(s, ctx);
            }
        }
        total = (int16_t)(total + k);
        bursts++;
        first = false;
        if (read_count(&count) < 0) { return MPU6050_ERR_BUS; }
        if (count >= 1024u) { if (more != NULL) { *more = true; } break; }
        n = (uint16_t)(count / rec);
    }
    return total;
}
int16_t mpu6050_drain(mpu6050_sample_cb cb, void *ctx, uint8_t *overrun, bool *more)
{
    return drain_core(0u, cb, NULL, ctx, overrun, more);
}

int16_t mpu6050_drain_imu(mpu6050_imu_cb cb, void *ctx, uint8_t *overrun, bool *more)
{
    return drain_core(1u, NULL, cb, ctx, overrun, more);
}
// [END AI-GENERATED]
