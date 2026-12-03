// [AI-GENERATED: Claude Code]
/*
 * fake_mpu6050.h - register-file model of an MPU6050 on I2C, used to test mpu6050.c on the host and
 * under sim16. Written from MPU_spec.md section 0 (facts), not from mpu6050.c. It implements
 * mpu6050_hal_write / mpu6050_hal_read (mpu6050_hal.h).
 *
 * Modelled: answering address (0x68 / 0x69 / none) and configurable WHO_AM_I; reset values
 * (PWR_MGMT_1 = 0x40, WHO_AM_I = 0x68, rest 0); read-only registers (INT_STATUS, FIFO_COUNT H/L,
 * WHO_AM_I) ignore writes; burst reads auto-increment except at FIFO_R_W (0x74) where each byte
 * pops the FIFO; a byte-level 1024-byte FIFO; a sensor sample is 6 bytes (XH XL YH YL ZH ZL), or 12 with the gyro words
 * appended when FIFO_EN bits 6:4 are set, and is only stored while awake (PWR_MGMT_1 bit 6 = 0),
 * USER_CTRL bit 6 = 1 and FIFO_EN bit 3 or bits 6:4 set;
 * overflow drops the OLDEST bytes and sets INT_STATUS bit 4; INT_STATUS clears when read;
 * an empty FIFO read returns the last byte read; USER_CTRL bit 2 resets the FIFO only while bit 6
 * of the written value is 0 and never reads back as 1; fault injection; a HAL call log.
 */
#ifndef FAKE_MPU6050_H
#define FAKE_MPU6050_H

#include <stdint.h>

#define FAKE_LOG_MAX   64u    /**< Log entries kept (later calls are counted but not stored). */
#define FAKE_FIFO_SIZE 1024u  /**< FIFO capacity in bytes. */
#define FAKE_F_NACK    0x01u  /**< Log flag: the call was NACKed (no effect, HAL returned -1). */

/** One logged HAL call. */
typedef struct {
    uint8_t is_read;  /**< 1 = read, 0 = write */
    uint8_t addr;     /**< 7-bit address used */
    uint8_t reg;      /**< register (start register for a read) */
    uint8_t n;        /**< bytes read (1 for a write) */
    uint8_t val;      /**< write: value written; read: first byte returned (0 if NACKed) */
    uint8_t flags;    /**< FAKE_F_* */
} fake_txn_t;

/**
 * Reset the whole fake: registers to power-on, FIFO empty, log cleared, all faults off,
 * WHO_AM_I = 0x68, sample sequence counter = 0.
 *
 * @param present_addr 7-bit address the sensor answers on (0x68 or 0x69), or 0 for no sensor.
 * @return None.
 */
void fake_reset(uint8_t present_addr);

/**
 * Set the WHO_AM_I value the sensor returns.
 *
 * @param who Value of register 0x75.
 * @return None.
 */
void fake_set_who(uint8_t who);

/**
 * Deterministic raw 16-bit big-endian word of sample number seq on sensor axis 0..2 (a mixed
 * pseudo-random value, all 16 bits significant).
 *
 * @param seq Sample sequence number (0 = first sample ever stored after fake_reset).
 * @param axis Sensor axis, 0 = X, 1 = Y, 2 = Z.
 * @return The 16-bit word (high byte is sent first).
 */
uint16_t fake_sample_word(uint16_t seq, uint8_t axis);

// [AI-GENERATED: Claude Code]  (MPU-3T)
/**
 * Deterministic raw 16-bit gyro word of sample number seq on sensor axis 0..2. Hits 0x8000 (-32768)
 * on every axis once in 9 samples and 0x7FFF once in 13, the rest is mixed pseudo-random.
 *
 * @param seq Sample sequence number.
 * @param axis Sensor axis, 0 = X, 1 = Y, 2 = Z.
 * @return The 16-bit word (high byte is sent first).
 */
uint16_t fake_gyro_word(uint16_t seq, uint8_t axis);

/**
 * The FIFO record of sample number seq for the CURRENT FIFO_EN register: accel XH..ZL when bit 3 is
 * set, then GXH GXL (bit 6), GYH GYL (bit 5), GZH GZL (bit 4); TEMP and slaves are not modelled.
 *
 * @param seq Sample sequence number.
 * @param out Up to 12 bytes of output.
 * @return Record length in bytes (6 accel only, 12 with all gyros, 0 if nothing is enabled).
 */
uint8_t fake_record_bytes(uint16_t seq, uint8_t out[12]);
// [END AI-GENERATED]

/**
 * The six FIFO bytes of sample number seq: XH XL YH YL ZH ZL.
 *
 * @param seq Sample sequence number.
 * @param out Six bytes of output.
 * @return None.
 */
void fake_sample_bytes(uint16_t seq, uint8_t out[6]);

/**
 * The sensor produces count samples (sequence numbers continue from fake_next_seq). Each sample
 * is stored only if the sensor is awake, USER_CTRL FIFO_EN = 1 and FIFO_EN reg bit 3 = 1;
 * otherwise it is lost and the sequence counter does not advance. A store into a full FIFO drops
 * the oldest byte and sets the INT_STATUS overflow bit.
 *
 * @param count Number of samples.
 * @return Number of samples accepted.
 */
uint16_t fake_push_samples(uint16_t count);
/* MPU-3T: a sample stored while FIFO_EN has XG/YG/ZG (bits 6:4) set is a longer record: accel words
 * first (if bit 3), then the enabled gyro words, in register order (0x78 = 12 bytes). */

/**
 * Append raw bytes to the FIFO (a partial sample, a misaligned tail). Same gating and overflow
 * rules as fake_push_samples; the sequence counter is not touched.
 *
 * @param bytes Source bytes.
 * @param n Number of bytes.
 * @return Number of bytes accepted (0 when gated off).
 */
uint16_t fake_push_bytes(const uint8_t *bytes, uint16_t n);

/**
 * After every HAL read that pops at least one FIFO byte, the sensor produces k more samples
 * ("samples arriving between bursts"), up to total_cap samples in all.
 *
 * @param k Samples per burst read (0 = off).
 * @param total_cap Maximum samples added this way in total.
 * @return None.
 */
void fake_set_arrivals(uint8_t k, uint16_t total_cap);

/**
 * Remove n bytes from the head of the FIFO without touching any flag (test-side helper to build
 * a FIFO whose count is below 1024 although INT_STATUS shows an overflow).
 *
 * @param n Bytes to drop (clamped to the level).
 * @return None.
 */
void fake_drop_bytes(uint16_t n);

/**
 * Overwrite the pending INT_STATUS value (what the next read of 0x3A returns, then it clears).
 *
 * @param v New INT_STATUS value.
 * @return None.
 */
void fake_set_int_status(uint8_t v);

/**
 * Sequence number the next accepted sample will get (= samples accepted so far).
 *
 * @return Next sequence number.
 */
uint16_t fake_next_seq(void);

/**
 * Bytes currently in the FIFO.
 *
 * @return 0..1024.
 */
uint16_t fake_fifo_bytes(void);

/**
 * Number of FIFO bytes lost to overflow since fake_reset.
 *
 * @return Dropped byte count (saturates at 65535).
 */
uint16_t fake_dropped(void);

/**
 * True when the FIFO is accepting samples (awake, USER_CTRL bit 6, FIFO_EN bit 3 or bits 6:4).
 *
 * @return 1 if active, else 0.
 */
uint8_t fake_fifo_active(void);

/**
 * Stored content of a register, read without side effects and without a log entry (INT_STATUS
 * returns the pending value without clearing it; FIFO_COUNT returns the live count bytes).
 *
 * @param reg Register address 0x00..0x7F.
 * @return Stored value.
 */
uint8_t fake_reg(uint8_t reg);

/**
 * Empty the call log and restart the call counter (fake_calls) and the fail-after budget count.
 *
 * @return None.
 */
void fake_clear_log(void);

/**
 * Number of logged calls (capped at FAKE_LOG_MAX).
 *
 * @return Entries available.
 */
uint16_t fake_log_count(void);

/**
 * Number of HAL calls made since the last fake_clear_log / fake_reset (not capped).
 *
 * @return Call count (saturates at 65535).
 */
uint16_t fake_calls(void);

/**
 * Access one logged call.
 *
 * @param i Index 0 .. fake_log_count() - 1, oldest first.
 * @return Pointer to the entry (valid until the next fake_clear_log / fake_reset).
 */
const fake_txn_t *fake_log_get(uint16_t i);

/**
 * Fault: NACK every call from now on (1) or stop doing so (0).
 *
 * @param on 1 = NACK everything, 0 = off.
 * @return None.
 */
void fake_nack_all(uint8_t on);

/**
 * Fault: the next n HAL calls succeed normally, every call after that is NACKed.
 *
 * @param n Number of calls that still succeed; 0xFFFF disables the fault.
 * @return None.
 */
void fake_fail_after(uint16_t n);

/**
 * Fault: the next `after` HAL calls succeed, then the next `len` calls are NACKed, then the bus
 * works again (a one-call glitch is after = n, len = 1). Replaces any earlier fail setting.
 *
 * @param after Calls that still succeed.
 * @param len NACKed calls (0xFFFF = for ever, same as fake_fail_after).
 * @return None.
 */
void fake_fail_window(uint16_t after, uint16_t len);

/**
 * Fault: flip bit 0 of the value returned the nth time this register is read (reads counted from
 * now, one count per byte read from that register address).
 *
 * @param reg Register address, or 0xFF to disable.
 * @param nth 1-based read number to corrupt (1 = the first read after arming).
 * @return None.
 */
void fake_corrupt_readback(uint8_t reg, uint8_t nth);

#endif
// [END AI-GENERATED]
