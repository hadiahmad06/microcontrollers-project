// [AI-GENERATED: Claude Code]
/*
 * fake_sensor.h - MPU6050 register-file fake with EXPLICIT samples (test-only), for the gesture suite.
 * Written from the MPU spec sections 0, 3 and 4 (InvenSense register map RM-MPU-6000A-00 rev 4.0): answering
 * address 0x68 / 0x69 / none, WHO_AM_I, reset values, read-back of the config registers, burst reads with
 * register auto-increment except at FIFO_R_W (0x74), a byte-level 1024-byte FIFO that fills only while the
 * chip is awake and USER_CTRL bit 6 and FIFO_EN bit 3 are set, 6 bytes per pushed sample (XH XL YH YL ZH ZL,
 * value = sample << 4), overflow = oldest bytes dropped + INT_STATUS bit 4 (cleared on read), FIFO_COUNT H/L,
 * FIFO_RESET (USER_CTRL bit 2, self-clearing, effective only while USER_CTRL bit 6 = 0).
 * The pushed samples are given by the caller; samples that the driver can no longer read (dropped by the
 * overflow, or still in the FIFO when the FIFO is reset) are reported as seq ranges.
 * Implements mpu6050_hal_write / mpu6050_hal_read.
 */
#ifndef FAKE_SENSOR_H
#define FAKE_SENSOR_H

#include <stdbool.h>
#include <stdint.h>

/**
 * Reset the fake to power-on state (all registers at their reset values, FIFO empty, no bus fault).
 * @param present_addr 7-bit address the sensor answers on (0x68 / 0x69) or 0 for no sensor
 * @param who          WHO_AM_I value returned (0x68 for a real MPU6050)
 * @param corrupt_reg  register whose reads have bit 0 flipped, or 0xFF for none
 */
void fs_reset(uint8_t present_addr, uint8_t who, uint8_t corrupt_reg);
/** Push one wand-frame sample (12-bit range) as 6 FIFO bytes; dropped unless the FIFO is filling.
 *  @param s x, y, z in [-2048, 2047] (the board axes table is assumed to be the identity) */
void fs_push(const int16_t s[3]);
/** @return unread whole samples in the FIFO (bytes / 6, 0..170) */
uint8_t fs_level(void);
/** Has the INT pin pulsed (FIFO overflow with INT_ENABLE bit 4 set) since the last call? Reads and clears.
 *  @return true once per overflow event */
bool fs_take_int(void);
/** Bus-error injection: every I2C call NACKs once n more samples were read out of the FIFO (the transfer that
 *  crosses the limit still completes; n = 0: from now on). @param n samples */
void fs_bus_fail_after(uint8_t n);
/** Clear the bus-error injection. */
void fs_bus_ok(void);
/** @return number of samples pushed into an active FIFO so far (sequence number of the next one) */
uint16_t fs_next_seq(void);
/** @return number of lost-sample seq ranges recorded (max 8) */
uint8_t fs_gap_count(void);
/** Read one lost range. @param i index @param first first lost seq @param cnt samples lost */
void fs_gap(uint8_t i, uint16_t *first, uint16_t *cnt);

#endif /* FAKE_SENSOR_H */
// [END AI-GENERATED]
