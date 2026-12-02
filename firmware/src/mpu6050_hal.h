// [AI-GENERATED: Claude Code]
/**
 * @file mpu6050_hal.h
 * @brief The only hardware dependency of mpu6050.c: a synchronous I2C master (ticket MPU-1, C6.1).
 *
 * The board implements these two functions on I2C1 (400 kHz, C6.1) in firmware/hal/pic24/mpu6050_hal_pic24.c;
 * the host tests implement them with a fake sensor. Both calls block until the transfer is complete or failed
 * and are called from the main loop only (C1.4), never from an ISR.
 */
#ifndef MPU6050_HAL_H
#define MPU6050_HAL_H

#include <stdint.h>

/**
 * Write one register of a 7-bit-addressed I2C device.
 * @param addr7 7-bit device address (0x68 or 0x69 for the MPU6050)
 * @param reg   register address
 * @param val   byte to write
 * @return 0 on success, < 0 on bus error or NACK
 */
int8_t mpu6050_hal_write(uint8_t addr7, uint8_t reg, uint8_t val);

/**
 * Read n bytes starting at a register (start, address + W, reg, repeated start, address + R, n bytes, stop).
 * The MPU6050 increments the register address by itself during a burst (no flag bit in reg), except at
 * FIFO_R_W (0x74), where every byte read comes from the FIFO ([PS] section 9.3, [RM] section 4.33).
 * @param addr7 7-bit device address
 * @param reg   first register address
 * @param buf   destination, at least n bytes
 * @param n     number of bytes to read (>= 1)
 * @return 0 on success, < 0 on bus error or NACK
 */
int8_t mpu6050_hal_read(uint8_t addr7, uint8_t reg, uint8_t *buf, uint8_t n);

#endif /* MPU6050_HAL_H */
// [END AI-GENERATED]
