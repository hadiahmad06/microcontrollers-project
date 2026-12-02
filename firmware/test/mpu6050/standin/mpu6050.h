// [AI-GENERATED: Claude Code]
/* STAND-IN (harness proof only, from MPU_spec.md section 2; the real file is firmware/src/mpu6050.h). */
#ifndef MPU6050_H
#define MPU6050_H
#include <stdint.h>
#include <stdbool.h>
#include "board_axes.h"

#define MPU6050_OK         0
#define MPU6050_ERR_SENSOR (-2)
#define MPU6050_ERR_BUS    (-3)
#define MPU6050_BURST_MAX  16u

/** Per-sample callback: s = remapped X, Y, Z in [-2048, 2047]; ctx is the caller's pointer. */
typedef void (*mpu6050_sample_cb)(const int16_t s[3], void *ctx);

/**
 * Probe, configure and start the sensor (spec section 3).
 *
 * @param axes Axis table, NULL = identity; kept by pointer.
 * @return MPU6050_OK, MPU6050_ERR_SENSOR (nobody with WHO_AM_I 0x68) or MPU6050_ERR_BUS.
 */
int8_t mpu6050_init(const board_axes_t *axes);

/**
 * @return 0x68 or 0x69 after a successful init, else 0.
 */
uint8_t mpu6050_address(void);

/**
 * @return WHO_AM_I byte of the last successful probe read in the last init (0 if none answered).
 */
uint8_t mpu6050_who_am_i(void);

/**
 * Decode one 6-byte FIFO sample (spec section 1).
 *
 * @param raw XH XL YH YL ZH ZL.
 * @param axes Axis table, NULL = identity.
 * @param out Three remapped values.
 * @return None.
 */
void mpu6050_unpack(const uint8_t raw[6], const board_axes_t *axes, int16_t out[3]);

/**
 * Drain the FIFO (spec section 4).
 *
 * @param cb Called once per sample, in order.
 * @param ctx Passed to cb.
 * @param overrun Out: 1 on FIFO overflow (may be NULL).
 * @param more Out: true if more data is waiting (may be NULL).
 * @return Samples delivered, or MPU6050_ERR_BUS.
 */
int16_t mpu6050_drain(mpu6050_sample_cb cb, void *ctx, uint8_t *overrun, bool *more);

#endif
// [END AI-GENERATED]
