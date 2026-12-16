// [AI-GENERATED: Claude Code]
/**
 * @file mpu6050.h
 * @brief MPU6050 accelerometer driver over an I2C HAL (ticket MPU-1; contracts C0, C1, C6.1), plus an accel + gyro
 *        variant used by the gesture pipeline (ticket MPU-3, docs/agent/hadi/briefs/MODE5_spec.md; CONTRACTS C8).
 *
 * 100 Hz sample rate (DLPF 44 Hz), +/-4 g, gyro in standby, accelerometer-only 1024-byte FIFO,
 * INT pin pulses on a FIFO overflow. Samples are reduced to 12 bits (>> 4): 512 counts per g (C1.1).
 * Spec: docs/agent/hadi/briefs/MPU_spec.md. Register facts: InvenSense RM-MPU-6000A-00 Rev 4.0
 * (https://cdiweb.com/datasheets/invensense/RM-MPU-6000A.pdf) and PS-MPU-6000A-00 Rev 3.4
 * (https://components101.com/sites/default/files/component_datasheet/MPU6050-DataSheet.pdf).
 * No float, no malloc, no blocking delays; the HAL (mpu6050_hal.h) is the only hardware access.
 */
#ifndef MPU6050_H
#define MPU6050_H

#include <stdint.h>
#include <stdbool.h>
#include "board_axes.h"

#define MPU6050_OK          0
#define MPU6050_ERR_SENSOR (-2)  /**< no WHO_AM_I = 0x68 at 0x68 or 0x69 (matches gesture_init's -2) */
#define MPU6050_ERR_BUS    (-3)  /**< HAL error or config read-back mismatch */
#define MPU6050_BURST_MAX  16u   /**< samples per burst read (C1.10: 96 B staging) */
#define MPU6050_IMU_BURST_MAX 8u /**< accel + gyro records per burst read (8 x 12 B = the same 96 B staging) */

/** Receives one sample in wand frame, int16 in [-2048, 2047] (C1.1). ctx is passed through. */
typedef void (*mpu6050_sample_cb)(const int16_t s[3], void *ctx);

/** Receives one accel + gyro sample in wand frame (gesture pipeline and FRAME VIEW, MODE5_spec.md section 1). a: accel as for
 *  mpu6050_sample_cb (512 counts/g). g: raw gyro int16, 32.8 counts per deg/s (+/-1000 deg/s), remapped with the
 *  same axis table (a negated -32768 is clamped to 32767). ctx is passed through. */
typedef void (*mpu6050_imu_cb)(const int16_t a[3], const int16_t g[3], void *ctx);

/**
 * Probe, configure and start the sensor (spec section 3: C6.1, C1.4, C0).
 * @param axes sensor-to-wand axis table, kept by pointer (must outlive the driver); NULL selects the identity
 *             table. A table entry with src > 2 is treated as 0; a sign other than -1 is treated as +1.
 *             Init stops at the first fault. On any failure after the probe it makes one best-effort write
 *             PWR_MGMT_1 = 0x40 (sleep, result ignored) and mpu6050_address() then returns 0.
 * @return MPU6050_OK, MPU6050_ERR_SENSOR (no WHO_AM_I = 0x68 at 0x68/0x69) or
 *         MPU6050_ERR_BUS (HAL error, or a config register read back differently)
 */
int8_t mpu6050_init(const board_axes_t *axes);

/**
 * Like mpu6050_init, but with the gyroscopes on (gesture pipeline since CONTRACTS.md C0/C8 2026-12-08; MODE5_spec.md
 * section 1): PWR_MGMT_1 = 0x09 (PLL on the X gyro), PWR_MGMT_2 = 0x00, GYRO_CONFIG = 0x10 (+/-1000 deg/s),
 * FIFO_EN = 0x78 (12-byte accel + gyro records). Read the FIFO with mpu6050_drain_imu after this.
 * @param axes as for mpu6050_init
 * @return as for mpu6050_init
 */
int8_t mpu6050_init_imu(const board_axes_t *axes);

/**
 * I2C address found by init.
 * @return 0x68 or 0x69 after a successful init, otherwise 0
 */
uint8_t mpu6050_address(void);

/**
 * WHO_AM_I byte seen by the last init (bench diagnostics: clone chips answer 0x70, 0x72 or 0x98).
 * @return the value of the last successful WHO_AM_I read during the last init, 0 if no address answered
 */
uint8_t mpu6050_who_am_i(void);

/**
 * Convert one 6-byte FIFO record (XH, XL, YH, YL, ZH, ZL) to wand-frame samples (C1.1, C1.3).
 * @param raw  six bytes as read from the FIFO
 * @param axes axis table (NULL = identity; src > 2 is treated as 0, sign other than -1 as +1)
 * @param out  receives wand X, Y, Z, each in [-2048, 2047]
 */
void mpu6050_unpack(const uint8_t raw[6], const board_axes_t *axes, int16_t out[3]);

/**
 * Drain the FIFO (spec section 4: C1.4, C1.6): at most 4 bursts of <= 16 samples per call, samples delivered
 * strictly in order. On a FIFO overflow the FIFO is reset and no sample is delivered. If a FIFO burst read fails,
 * the FIFO is reset as well (a part-read leaves it misaligned), at once or, if the bus is still down, at the start of
 * the next call, which then delivers nothing and reports the overrun.
 * @param cb       called once per sample, in order (must not be NULL)
 * @param ctx      passed to cb
 * @param overrun  set to 1 if samples were lost: the FIFO had overflowed, or a FIFO burst read failed (the FIFO was
 *                 or will be reset), else 0 (may be NULL)
 * @param more     set true if the call stopped at the 4-burst bound with >= 16 samples left, or saw the FIFO
 *                 fill up during the call (may be NULL)
 * @return samples delivered (>= 0) or MPU6050_ERR_BUS (bus error, or no successful accel-only init: no HAL call
 *         is made); samples delivered before a bus error stay delivered
 */
int16_t mpu6050_drain(mpu6050_sample_cb cb, void *ctx, uint8_t *overrun, bool *more);

/**
 * Drain the accel + gyro FIFO after mpu6050_init_imu: same rules as mpu6050_drain with 12-byte records, at most
 * 8 bursts of <= 8 samples per call (64 samples).
 * @param cb       called once per sample, in order (must not be NULL)
 * @param ctx      passed to cb
 * @param overrun  as for mpu6050_drain (may be NULL)
 * @param more     set true if the call stopped at the 8-burst bound with >= 8 samples left, or saw the FIFO fill
 *                 up during the call (may be NULL)
 * @return samples delivered (>= 0) or MPU6050_ERR_BUS (bus error, no successful init, or the last successful init
 *         was mpu6050_init: no HAL call is made in the last two cases). mpu6050_drain likewise returns
 *         MPU6050_ERR_BUS with no HAL call after mpu6050_init_imu.
 */
int16_t mpu6050_drain_imu(mpu6050_imu_cb cb, void *ctx, uint8_t *overrun, bool *more);

#endif /* MPU6050_H */
// [END AI-GENERATED]
