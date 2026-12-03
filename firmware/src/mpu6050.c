// [AI-GENERATED: Claude Code]
/**
 * @file mpu6050.c
 * @brief MPU6050 driver: probe, register config with read-back, FIFO drain, unpack + axis remap.
 *
 * Spec: docs/agent/hadi/briefs/MPU_spec.md sections 1-4; docs/agent/CONTRACTS.md C0, C1.1, C1.3, C1.4, C1.6,
 * C1.10, C6.1. Register facts: InvenSense RM-MPU-6000A-00 Rev 4.0 (03/09/2012),
 * https://cdiweb.com/datasheets/invensense/RM-MPU-6000A.pdf ([RM]), and PS-MPU-6000A-00 Rev 3.4 (08/19/2013),
 * https://components101.com/sites/default/files/component_datasheet/MPU6050-DataSheet.pdf ([PS]).
 * No code was borrowed; the drain loop and the axis remap follow our own former lis3dh.c (WP1-b).
 */
#include "mpu6050.h"
#include "mpu6050_hal.h"

/* Register addresses ([RM] section 3, register map table) */
#define REG_SMPLRT_DIV    0x19u
#define REG_CONFIG        0x1Au
#define REG_GYRO_CONFIG   0x1Bu
#define REG_ACCEL_CONFIG  0x1Cu
#define REG_FIFO_EN       0x23u
#define REG_INT_PIN_CFG   0x37u
#define REG_INT_ENABLE    0x38u
#define REG_INT_STATUS    0x3Au
#define REG_USER_CTRL     0x6Au
#define REG_PWR_MGMT_1    0x6Bu
#define REG_PWR_MGMT_2    0x6Cu
#define REG_FIFO_COUNTH   0x72u
#define REG_FIFO_R_W      0x74u
#define REG_WHO_AM_I      0x75u

#define WHO_AM_I_VALUE    0x68u   /* [RM] 4.34: upper six bits of the I2C address, AD0 not reflected */
#define INT_FIFO_OFLOW    0x10u   /* INT_STATUS bit 4 FIFO_OFLOW_INT ([RM] 4.17) */
#define FIFO_BYTES        1024u   /* FIFO size ([PS] 7.17); FIFO_COUNT never exceeds it */
#define BYTES_PER_SAMPLE  6u      /* ACCEL_XOUT_H .. ACCEL_ZOUT_L */
#define BYTES_PER_IMU     12u     /* ACCEL_XOUT_H .. ACCEL_ZOUT_L, GYRO_XOUT_H .. GYRO_ZOUT_L (MODE5_spec 1) */
#define MAX_BURSTS_IMU    8u      /* bursts per mpu6050_drain_imu call (64 samples) */
#define MAX_BURSTS        4u      /* bursts per mpu6050_drain call (64 samples, as in the former lis3dh.c ruling) */

/* USER_CTRL values ([RM] 4.29): bit 6 FIFO_EN, bit 5 I2C_MST_EN = 0, bit 4 I2C_IF_DIS = 0 (always 0 on the
 * MPU-6050), bit 2 FIFO_RESET (acts only while FIFO_EN = 0, clears itself), bits 1, 0 other resets = 0. */
#define USER_CTRL_OFF     0x00u   /* FIFO disabled, nothing reset */
#define USER_CTRL_RESET   0x04u   /* FIFO_RESET = 1 with FIFO_EN = 0 */
#define USER_CTRL_ON      0x40u   /* FIFO_EN = 1 */

#define MODE_NONE   0u   /* no successful init */
#define MODE_ACCEL  1u   /* mpu6050_init: 6-byte accel records */
#define MODE_IMU    2u   /* mpu6050_init_imu: 12-byte accel + gyro records */

static const board_axes_t s_identity = { {0u, 1u, 2u}, {1, 1, 1} };

static const board_axes_t *s_axes = &s_identity;
static uint8_t s_addr;                                        /* 0 until init succeeds */
static uint8_t s_who;                                         /* last WHO_AM_I read by the probe */
static uint8_t s_mode;                                        /* MODE_NONE until an init succeeds (mode guard) */
static bool    s_resync;                                      /* 1: a FIFO read failed and the FIFO could not be
                                                                 reset yet; the next drain resets it first */
static uint8_t s_stage[MPU6050_BURST_MAX * BYTES_PER_SAMPLE]; /* drain staging, 96 B (C1.10) */

/**
 * @brief Write a config register and read it back (every config write is verified, as in the former lis3dh.c).
 *
 * Uses the address found by the probe (s_addr), so it must only be called after the probe.
 *
 * @param reg  Register address.
 * @param val  Byte to write and expect back.
 * @return     MPU6050_OK if the write and the read-back succeeded and the read-back equals val;
 *             MPU6050_ERR_BUS on any HAL error or a read-back mismatch.
 */
static int8_t write_verify(uint8_t reg, uint8_t val)
{
    uint8_t rb = 0u;
    if (mpu6050_hal_write(s_addr, reg, val) < 0) {
        return MPU6050_ERR_BUS;
    }
    if (mpu6050_hal_read(s_addr, reg, &rb, 1u) < 0) {
        return MPU6050_ERR_BUS;
    }
    return (rb == val) ? MPU6050_OK : MPU6050_ERR_BUS;
}

/**
 * @brief Common exit for every init failure after a successful probe.
 *
 * Makes one best-effort write PWR_MGMT_1 = 0x40 (sleep) and ignores its result, then clears s_addr so that
 * mpu6050_address() returns 0 and mpu6050_drain refuses to run.
 *
 * @return always MPU6050_ERR_BUS.
 */
static int8_t init_fail(void)
{
    /* PWR_MGMT_1 = 0x40: DEVICE_RESET (7) = 0, SLEEP (6) = 1 (sleep mode), CYCLE (5) = 0, bit 4 reserved = 0,
     * TEMP_DIS (3) = 0, CLKSEL (2:0) = 000 internal 8 MHz. This is the power-on value ([RM] section 3). */
    (void)mpu6050_hal_write(s_addr, REG_PWR_MGMT_1, 0x40u);
    s_addr = 0u;
    s_mode = MODE_NONE;
    return MPU6050_ERR_BUS;
}

/**
 * @brief Read FIFO_COUNT: one 2-byte burst from FIFO_COUNTH, so the high byte is read first and latches both
 *        ([RM] 4.32).
 *
 * @param count  Receives the number of bytes in the FIFO (0..1024).
 * @return       0 on success, < 0 on a HAL error.
 */
static int8_t read_count(uint16_t *count)
{
    uint8_t b[2] = {0u, 0u};
    if (mpu6050_hal_read(s_addr, REG_FIFO_COUNTH, b, 2u) < 0) {
        return -1;
    }
    *count = (uint16_t)(((uint16_t)b[0] << 8) | b[1]);
    return 0;
}

/**
 * @brief Probe, configure and start the sensor; shared by mpu6050_init and mpu6050_init_imu.
 *
 * imu = false: the accel-only sequence of MPU_spec.md section 3 (HAL calls unchanged since MPU-1).
 * imu = true: MODE5_spec.md section 1: PWR_MGMT_1 0x09, PWR_MGMT_2 0x00, GYRO_CONFIG 0x10 after ACCEL_CONFIG,
 * FIFO_EN 0x78.
 *
 * @param axes  sensor-to-wand axis table (NULL = identity), kept by pointer.
 * @param imu   true for accel + gyro, false for accel only.
 * @return      MPU6050_OK, MPU6050_ERR_SENSOR or MPU6050_ERR_BUS.
 */
static int8_t init_common(const board_axes_t *axes, bool imu)
{
    static const uint8_t cand[2] = { 0x68u, 0x69u };
    uint8_t i;
    uint8_t who;
    uint8_t st = 0u;

    s_axes = (axes != 0) ? axes : &s_identity;
    s_addr = 0u;
    s_mode = MODE_NONE;
    s_resync = false;                  /* init resets the FIFO itself (step 11) */
    s_who = 0u;

    /* Probe 0x68 (AD0 low) then 0x69 (AD0 high) ([PS] 6.4); the first that answers WHO_AM_I = 0x68 wins. */
    for (i = 0u; i < 2u; i++) {
        who = 0u;
        if (mpu6050_hal_read(cand[i], REG_WHO_AM_I, &who, 1u) < 0) {  /* NACK = nobody here */
            continue;
        }
        s_who = who;
        if (who == WHO_AM_I_VALUE) {
            s_addr = cand[i];
            break;
        }
    }
    if (s_addr == 0u) {
        return MPU6050_ERR_SENSOR;
    }

    if (imu) {
        /* PWR_MGMT_1 = 0x09 ([RM] 4.30): DEVICE_RESET (7) = 0, SLEEP (6) = 0 (wake up), CYCLE (5) = 0, bit 4
         * reserved = 0, TEMP_DIS (3) = 1 (temperature sensor off), CLKSEL (2:0) = 001 PLL with X gyro reference
         * ("highly recommended" for stability when the gyros run, [RM] 4.30). */
        if (write_verify(REG_PWR_MGMT_1, 0x09u) != MPU6050_OK) { return init_fail(); }

        /* PWR_MGMT_2 = 0x00 ([RM] 4.31): LP_WAKE_CTRL (7:6) = 00, STBY_XA/YA/ZA (5:3) = 000 (accelerometer on),
         * STBY_XG/YG/ZG (2:0) = 000 (all three gyroscopes on). */
        if (write_verify(REG_PWR_MGMT_2, 0x00u) != MPU6050_OK) { return init_fail(); }
    } else {
        /* PWR_MGMT_1 = 0x08 ([RM] 4.30): DEVICE_RESET (7) = 0, SLEEP (6) = 0 (wake up), CYCLE (5) = 0, bit 4 reserved
         * = 0, TEMP_DIS (3) = 1 (temperature sensor off), CLKSEL (2:0) = 000 internal 8 MHz (needed: the gyros go to
         * standby). */
        if (write_verify(REG_PWR_MGMT_1, 0x08u) != MPU6050_OK) { return init_fail(); }

        /* PWR_MGMT_2 = 0x07 ([RM] 4.31): LP_WAKE_CTRL (7:6) = 00 (unused, CYCLE = 0), STBY_XA/YA/ZA (5:3) = 000
         * (accelerometer on), STBY_XG/YG/ZG (2:0) = 111 (gyroscopes in standby: accel-only current 500 uA,
         * [PS] 6.3). */
        if (write_verify(REG_PWR_MGMT_2, 0x07u) != MPU6050_OK) { return init_fail(); }
    }

    /* USER_CTRL = 0x00 ([RM] 4.29): FIFO_EN (6) = 0 so the FIFO_RESET below acts, I2C_MST_EN (5) = 0,
     * I2C_IF_DIS (4) = 0 (MPU-6050: always 0), FIFO_RESET (2) = 0, I2C_MST_RESET (1) = 0, SIG_COND_RESET (0) = 0. */
    if (write_verify(REG_USER_CTRL, USER_CTRL_OFF) != MPU6050_OK) { return init_fail(); }

    /* FIFO_EN = 0x00 ([RM] 4.7): TEMP/XG/YG/ZG/ACCEL/SLV2/SLV1/SLV0 _FIFO_EN (7:0) all 0: nothing into the FIFO yet. */
    if (write_verify(REG_FIFO_EN, 0x00u) != MPU6050_OK) { return init_fail(); }

    /* CONFIG = 0x03 ([RM] 4.3): bits 7:6 reserved = 0, EXT_SYNC_SET (5:3) = 000 (FSYNC input off),
     * DLPF_CFG (2:0) = 011: accel bandwidth 44 Hz, delay 4.9 ms; gyro output rate 1 kHz. */
    if (write_verify(REG_CONFIG, 0x03u) != MPU6050_OK) { return init_fail(); }

    /* SMPLRT_DIV = 0x09 ([RM] 4.2): Sample Rate = 1 kHz / (1 + 9) = 100 Hz (C0); the FIFO is written at this rate. */
    if (write_verify(REG_SMPLRT_DIV, 0x09u) != MPU6050_OK) { return init_fail(); }

    /* ACCEL_CONFIG = 0x08 ([RM] 4.5): XA_ST/YA_ST/ZA_ST (7:5) = 000 (no self-test), AFS_SEL (4:3) = 01 (+/-4 g,
     * 8192 LSB/g, [PS] 6.2), bits 2:0 = 000. */
    if (write_verify(REG_ACCEL_CONFIG, 0x08u) != MPU6050_OK) { return init_fail(); }

    if (imu) {
        /* GYRO_CONFIG = 0x10 ([RM] 4.4): XG_ST/YG_ST/ZG_ST (7:5) = 000 (no self-test), FS_SEL (4:3) = 10
         * (+/-1000 deg/s, 32.8 LSB/(deg/s), [RM] 4.19), bits 2:0 reserved = 000. */
        if (write_verify(REG_GYRO_CONFIG, 0x10u) != MPU6050_OK) { return init_fail(); }
    }

    /* INT_PIN_CFG = 0x00 ([RM] 4.15): INT_LEVEL (7) = 0 active high, INT_OPEN (6) = 0 push-pull,
     * LATCH_INT_EN (5) = 0 (50 us pulse), INT_RD_CLEAR (4) = 0 (status cleared only by reading INT_STATUS),
     * FSYNC_INT_LEVEL (3) = 0, FSYNC_INT_EN (2) = 0, I2C_BYPASS_EN (1) = 0, bit 0 reserved = 0. */
    if (write_verify(REG_INT_PIN_CFG, 0x00u) != MPU6050_OK) { return init_fail(); }

    /* INT_ENABLE = 0x10 ([RM] 4.16): bit 7 = 0, MOT_EN (6) = 0, bit 5 = 0, FIFO_OFLOW_EN (4) = 1 (INT pulses on a
     * FIFO overflow, C6.1), I2C_MST_INT_EN (3) = 0, bits 2:1 reserved = 0, DATA_RDY_EN (0) = 0. */
    if (write_verify(REG_INT_ENABLE, 0x10u) != MPU6050_OK) { return init_fail(); }

    /* USER_CTRL = 0x04 ([RM] 4.29): FIFO_RESET (2) = 1 while FIFO_EN (6) = 0 empties the FIFO; the bit clears
     * itself, so it is not read back. Other bits as above (0). */
    if (mpu6050_hal_write(s_addr, REG_USER_CTRL, USER_CTRL_RESET) < 0) { return init_fail(); }

    /* Read INT_STATUS once: its bits clear on read ([RM] 4.17), so a stale FIFO_OFLOW_INT is dropped. */
    if (mpu6050_hal_read(s_addr, REG_INT_STATUS, &st, 1u) < 0) { return init_fail(); }

    if (imu) {
        /* FIFO_EN = 0x78 ([RM] 4.7): TEMP_FIFO_EN (7) = 0, XG/YG/ZG_FIFO_EN (6:4) = 111, ACCEL_FIFO_EN (3) = 1,
         * SLV2/SLV1/SLV0_FIFO_EN (2:0) = 0. Data enters the FIFO in register order ([RM] 4.33): ACCEL_XOUT_H..
         * ACCEL_ZOUT_L (0x3B..0x40) then GYRO_XOUT_H..GYRO_ZOUT_L (0x43..0x48): 12 bytes per sample. */
        if (write_verify(REG_FIFO_EN, 0x78u) != MPU6050_OK) { return init_fail(); }
    } else {
        /* FIFO_EN = 0x08 ([RM] 4.7): ACCEL_FIFO_EN (3) = 1 (ACCEL_XOUT_H..ACCEL_ZOUT_L, 6 bytes per sample, high
         * byte first); TEMP_FIFO_EN (7), XG/YG/ZG_FIFO_EN (6:4), SLV2/SLV1/SLV0_FIFO_EN (2:0) = 0. */
        if (write_verify(REG_FIFO_EN, 0x08u) != MPU6050_OK) { return init_fail(); }
    }

    /* USER_CTRL = 0x40 ([RM] 4.29): FIFO_EN (6) = 1 (last: the FIFO starts filling at 100 Hz), all other bits 0. */
    if (write_verify(REG_USER_CTRL, USER_CTRL_ON) != MPU6050_OK) { return init_fail(); }

    s_mode = imu ? MODE_IMU : MODE_ACCEL;
    return MPU6050_OK;
}

int8_t mpu6050_init(const board_axes_t *axes)
{
    return init_common(axes, false);
}

int8_t mpu6050_init_imu(const board_axes_t *axes)
{
    return init_common(axes, true);
}

uint8_t mpu6050_address(void)
{
    return s_addr;
}

uint8_t mpu6050_who_am_i(void)
{
    return s_who;
}

void mpu6050_unpack(const uint8_t raw[6], const board_axes_t *axes, int16_t out[3])
{
    int16_t sv[3];
    uint8_t k;
    uint8_t s;
    const board_axes_t *a = (axes != 0) ? axes : &s_identity;

    for (k = 0u; k < 3u; k++) {
        /* C1.1: 16-bit two's complement, high byte first in the FIFO ([RM] 4.18, 4.33);
         * arithmetic shift right by 4 -> [-2048, 2047], 512 counts per g at +/-4 g. */
        int16_t w = (int16_t)(((uint16_t)raw[2u * k] << 8) | raw[2u * k + 1u]);
        sv[k] = (int16_t)(w >> 4);
    }
    for (k = 0u; k < 3u; k++) {
        s = a->src[k];
        if (s > 2u) {
            s = 0u;  /* defensive: a src entry > 2 is treated as 0 so a bad table cannot index out of range */
        }
        /* C1.3: wand axis k = sign * sensor axis src. -(-2048) = 2048 does not fit in the contract range,
         * so clamp it to 2047. */
        if (a->sign[k] == -1) {  /* sign -1 negates; any other value is treated as +1 */
            out[k] = (sv[s] == -2048) ? (int16_t)2047 : (int16_t)(-sv[s]);
        } else {
            out[k] = sv[s];
        }
    }
}

/**
 * @brief Empty the FIFO after an overflow: USER_CTRL 0x00 (FIFO off), 0x04 (FIFO_RESET while off), 0x40 (on).
 *
 * No read-back (FIFO_RESET clears itself, [RM] 4.29); the register values are those of init.
 *
 * @return 0 on success, < 0 on a HAL error.
 */
static int8_t fifo_reset(void)
{
    /* USER_CTRL = 0x00: FIFO_EN (6) = 0, everything else 0 (FIFO_RESET acts only while FIFO_EN = 0). */
    if (mpu6050_hal_write(s_addr, REG_USER_CTRL, USER_CTRL_OFF) < 0) { return -1; }
    /* USER_CTRL = 0x04: FIFO_RESET (2) = 1, FIFO_EN (6) = 0: empties the FIFO; the bit clears itself. */
    if (mpu6050_hal_write(s_addr, REG_USER_CTRL, USER_CTRL_RESET) < 0) { return -1; }
    /* USER_CTRL = 0x40: FIFO_EN (6) = 1, everything else 0: the FIFO fills again. */
    if (mpu6050_hal_write(s_addr, REG_USER_CTRL, USER_CTRL_ON) < 0) { return -1; }
    return 0;
}

/**
 * @brief Convert the 6 gyro bytes of a 12-byte record (GXH, GXL, GYH, GYL, GZH, GZL) to wand frame (MODE5_spec 1).
 *
 * Raw int16 (32.8 LSB per deg/s), not shifted; remapped with the same table rules as mpu6050_unpack. A negated
 * -32768 does not fit in int16, so it is clamped to 32767.
 *
 * @param raw   six bytes as read from the FIFO
 * @param axes  axis table (NULL = identity; src > 2 is treated as 0, sign other than -1 as +1)
 * @param out   receives wand X, Y, Z gyro counts
 */
static void unpack_gyro(const uint8_t raw[6], const board_axes_t *axes, int16_t out[3])
{
    int16_t sv[3];
    uint8_t k;
    uint8_t s;
    const board_axes_t *a = (axes != 0) ? axes : &s_identity;

    for (k = 0u; k < 3u; k++) {
        /* 16-bit two's complement, high byte first ([RM] 4.19, 4.33). */
        sv[k] = (int16_t)(((uint16_t)raw[2u * k] << 8) | raw[2u * k + 1u]);
    }
    for (k = 0u; k < 3u; k++) {
        s = a->src[k];
        if (s > 2u) {
            s = 0u;
        }
        if (a->sign[k] == -1) {
            out[k] = (sv[s] == INT16_MIN) ? (int16_t)INT16_MAX : (int16_t)(-sv[s]);
        } else {
            out[k] = sv[s];
        }
    }
}

/**
 * @brief FIFO drain shared by mpu6050_drain (6-byte records, 16 per burst, 4 bursts) and mpu6050_drain_imu
 *        (12-byte records, 8 per burst, 8 bursts). MPU_spec.md section 4 / MODE5_spec.md section 1.
 *
 * @param imu      true: 12-byte accel + gyro records delivered through icb; false: 6-byte records through cb.
 * @param cb       accel-only callback (used when imu is false)
 * @param icb      accel + gyro callback (used when imu is true)
 * @param ctx      passed to the callback
 * @param overrun  see mpu6050_drain (may be NULL)
 * @param more     see mpu6050_drain (may be NULL)
 * @return         samples delivered (>= 0) or MPU6050_ERR_BUS.
 */
static int16_t drain_common(bool imu, mpu6050_sample_cb cb, mpu6050_imu_cb icb, void *ctx,
                            uint8_t *overrun, bool *more)
{
    const uint8_t  rec     = imu ? (uint8_t)BYTES_PER_IMU : (uint8_t)BYTES_PER_SAMPLE;
    const uint16_t per     = imu ? (uint16_t)MPU6050_IMU_BURST_MAX : (uint16_t)MPU6050_BURST_MAX;
    const uint8_t  maxb    = imu ? (uint8_t)MAX_BURSTS_IMU : (uint8_t)MAX_BURSTS;
    uint8_t  st = 0u;
    uint16_t count = 0u;
    uint16_t n;
    uint8_t  k;
    uint8_t  j;
    uint8_t  bursts = 0u;
    bool     first = true;
    int16_t  total = 0;
    int16_t  sample[3];
    int16_t  gyro[3];

    if (overrun != 0) { *overrun = 0u; }
    if (more != 0)    { *more = false; }
    if (s_addr == 0u) { return MPU6050_ERR_BUS; }  /* no successful init: no HAL call */
    if (s_mode != (imu ? MODE_IMU : MODE_ACCEL)) {
        return MPU6050_ERR_BUS;                     /* mode guard: the FIFO record size would be wrong; no HAL call */
    }

    if (s_resync) {
        /* An earlier FIFO read failed part-way and its reset failed too: the byte stream may be misaligned,
         * so every later sample would be garbage. Reset now and report the dropped samples as an overrun. */
        if (overrun != 0) { *overrun = 1u; }
        if (fifo_reset() < 0) {
            return MPU6050_ERR_BUS;
        }
        s_resync = false;
        return 0;
    }

    if (mpu6050_hal_read(s_addr, REG_INT_STATUS, &st, 1u) < 0) {
        return MPU6050_ERR_BUS;
    }
    if (read_count(&count) < 0) {
        return MPU6050_ERR_BUS;
    }
    if (((st & INT_FIFO_OFLOW) != 0u) || (count >= FIFO_BYTES)) {
        /* C1.6: the oldest bytes were overwritten ([RM] 4.33) and 1024 is a multiple of neither 6 nor 12, so what
         * is left is misaligned: drop it all and report the overrun. */
        if (overrun != 0) { *overrun = 1u; }
        if (fifo_reset() < 0) {
            return MPU6050_ERR_BUS;
        }
        return 0;
    }
    n = (uint16_t)(count / rec);  /* whole records; a partial one stays for the next drain */

    for (;;) {
        /* First pass: stop when empty. Re-reads: stop when fewer than a full burst is left (C1.4). */
        if (first ? (n == 0u) : (n < per)) {
            break;
        }
        if (bursts >= maxb) {
            if (more != 0) { *more = true; }
            break;
        }
        first = false;
        k = (n < per) ? (uint8_t)n : (uint8_t)per;

        /* One burst of rec*k bytes (<= 96) from FIFO_R_W: every byte comes from the FIFO ([RM] 4.33). */
        if (mpu6050_hal_read(s_addr, REG_FIFO_R_W, s_stage, (uint8_t)(k * rec)) < 0) {
            /* Bytes may already have left the FIFO, so it is no longer aligned to records (bench 2026-12-02:
             * one I2C glitch turned every later sample into garbage). Drop the FIFO now; if the bus is still down,
             * the next call resets it first. The samples of this burst are lost: report an overrun. */
            if (overrun != 0) { *overrun = 1u; }
            s_resync = (fifo_reset() < 0);
            return MPU6050_ERR_BUS;
        }
        for (j = 0u; j < k; j++) {
            const uint8_t *r = &s_stage[(uint8_t)(j * rec)];
            mpu6050_unpack(r, s_axes, sample);
            if (imu) {
                unpack_gyro(&r[6], s_axes, gyro);
                icb(sample, gyro, ctx);
            } else {
                cb(sample, ctx);
            }
        }
        total = (int16_t)(total + k);
        bursts++;

        if (read_count(&count) < 0) {
            return MPU6050_ERR_BUS;
        }
        if (count >= FIFO_BYTES) {
            /* Filled up during this call: the next call sees FIFO_OFLOW_INT and resets the FIFO. */
            if (more != 0) { *more = true; }
            break;
        }
        n = (uint16_t)(count / rec);
    }
    return total;
}

int16_t mpu6050_drain(mpu6050_sample_cb cb, void *ctx, uint8_t *overrun, bool *more)
{
    return drain_common(false, cb, 0, ctx, overrun, more);
}

int16_t mpu6050_drain_imu(mpu6050_imu_cb cb, void *ctx, uint8_t *overrun, bool *more)
{
    return drain_common(true, 0, cb, ctx, overrun, more);
}
// [END AI-GENERATED]
