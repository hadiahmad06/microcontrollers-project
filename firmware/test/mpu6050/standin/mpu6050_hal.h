// [AI-GENERATED: Claude Code]
/* STAND-IN (harness proof only; the real file is firmware/src/mpu6050_hal.h). */
#ifndef MPU6050_HAL_H
#define MPU6050_HAL_H
#include <stdint.h>

/**
 * Write one register over I2C.
 *
 * @param addr7 7-bit device address.
 * @param reg Register address.
 * @param val Value to write.
 * @return 0 on success, negative on a bus error or NACK.
 */
int8_t mpu6050_hal_write(uint8_t addr7, uint8_t reg, uint8_t val);

/**
 * Read n bytes starting at a register. The device auto-increments the register address, except
 * at FIFO_R_W (0x74), where every byte comes from the FIFO.
 *
 * @param addr7 7-bit device address.
 * @param reg Start register.
 * @param buf Destination.
 * @param n Number of bytes, at least 1.
 * @return 0 on success, negative on a bus error or NACK.
 */
int8_t mpu6050_hal_read(uint8_t addr7, uint8_t reg, uint8_t *buf, uint8_t n);

#endif
// [END AI-GENERATED]
