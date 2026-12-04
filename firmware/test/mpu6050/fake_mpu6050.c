// [AI-GENERATED: Claude Code]
/*
 * fake_mpu6050.c - register-file model of an MPU6050 (see fake_mpu6050.h). Written from
 * MPU_spec.md section 0, not from mpu6050.c.
 */
#include <stddef.h>
#include "fake_mpu6050.h"
#include "mpu6050_hal.h"

#define R_FIFO_EN     0x23u
#define R_INT_STATUS  0x3Au
#define R_USER_CTRL   0x6Au
#define R_PWR_MGMT_1  0x6Bu
#define R_COUNT_H     0x72u
#define R_COUNT_L     0x73u
#define R_FIFO_RW     0x74u
#define R_WHO_AM_I    0x75u

static uint8_t g_present;
static uint8_t g_who;
static uint8_t g_regs[128];
static uint8_t g_int_status;
static uint8_t g_fifo[FAKE_FIFO_SIZE];
static uint16_t g_head;
static uint16_t g_count;
static uint8_t g_last;
static uint16_t g_dropped;
static uint16_t g_seq;
static fake_txn_t g_log[FAKE_LOG_MAX];
static uint16_t g_nlog;
static uint16_t g_calls;
static uint8_t g_nack_all;
static uint8_t g_fail_armed;
static uint16_t g_fail_left;
static uint16_t g_fail_len;      /* NACKed calls left once g_fail_left is used up; 0xFFFF = for ever */
static uint8_t g_corrupt_reg;
static uint8_t g_corrupt_nth;
static uint8_t g_corrupt_seen;
static uint8_t g_arr_k;
static uint16_t g_arr_left;

void fake_reset(uint8_t present_addr)
{
    uint16_t i;
    g_present = present_addr;
    g_who = 0x68u;
    for (i = 0u; i < 128u; i++) { g_regs[i] = 0u; }
    g_regs[R_PWR_MGMT_1] = 0x40u;     /* SLEEP = 1 at power-on (spec section 0) */
    g_int_status = 0u;
    g_head = 0u;
    g_count = 0u;
    g_last = 0u;
    g_dropped = 0u;
    g_seq = 0u;
    g_nack_all = 0u;
    g_fail_armed = 0u;
    g_fail_left = 0u;
    g_fail_len = 0xFFFFu;
    g_corrupt_reg = 0xFFu;
    g_corrupt_nth = 0u;
    g_corrupt_seen = 0u;
    g_arr_k = 0u;
    g_arr_left = 0u;
    fake_clear_log();
}

void fake_set_who(uint8_t who) { g_who = who; }

uint16_t fake_sample_word(uint16_t seq, uint8_t axis)
{
    uint32_t x = ((uint32_t)seq * 2654435761u) + ((uint32_t)axis * 40503u) + 12345u;
    x ^= x >> 15;
    x *= 2246822519u;
    x ^= x >> 13;
    x *= 3266489917u;
    x ^= x >> 16;
    return (uint16_t)(x & 0xFFFFu);
}

void fake_sample_bytes(uint16_t seq, uint8_t out[6])
{
    uint8_t a;
    for (a = 0u; a < 3u; a++) {
        uint16_t w = fake_sample_word(seq, a);
        out[2u * a] = (uint8_t)(w >> 8);
        out[2u * a + 1u] = (uint8_t)(w & 0xFFu);
    }
}

// [AI-GENERATED: Claude Code]  (MPU-3T: gyro in the FIFO)
uint16_t fake_gyro_word(uint16_t seq, uint8_t axis)
{
    uint32_t x;
    /* regular extremes: -32768 on every axis once in 9 samples, +32767 once in 13 */
    if ((((uint32_t)seq + 5u * (uint32_t)axis) % 9u) == 0u) { return 0x8000u; }
    if ((((uint32_t)seq + 2u * (uint32_t)axis) % 13u) == 0u) { return 0x7FFFu; }
    x = ((uint32_t)seq * 2246822519u) + ((uint32_t)axis * 61729u) + 777u;
    x ^= x >> 16;
    x *= 2654435761u;
    x ^= x >> 13;
    x *= 668265263u;
    x ^= x >> 15;
    return (uint16_t)(x & 0xFFFFu);
}

uint8_t fake_record_bytes(uint16_t seq, uint8_t out[12])
{
    uint8_t n = 0u;
    uint8_t a;
    uint8_t en = g_regs[R_FIFO_EN];
    if ((en & 0x08u) != 0u) {                     /* ACCEL_FIFO_EN: registers 59..64 come first */
        for (a = 0u; a < 3u; a++) {
            uint16_t w = fake_sample_word(seq, a);
            out[n++] = (uint8_t)(w >> 8);
            out[n++] = (uint8_t)(w & 0xFFu);
        }
    }
    for (a = 0u; a < 3u; a++) {                   /* XG (bit 6), YG (bit 5), ZG (bit 4): registers 67..72 */
        if ((en & (uint8_t)(0x40u >> a)) != 0u) {
            uint16_t w = fake_gyro_word(seq, a);
            out[n++] = (uint8_t)(w >> 8);
            out[n++] = (uint8_t)(w & 0xFFu);
        }
    }
    return n;
}
// [END AI-GENERATED]

uint8_t fake_fifo_active(void)
{
    /* accepting data when awake, USER_CTRL FIFO_EN, and at least one of ACCEL / XG / YG / ZG enabled */
    return (uint8_t)(((g_regs[R_PWR_MGMT_1] & 0x40u) == 0u) &&
                     ((g_regs[R_USER_CTRL] & 0x40u) != 0u) &&
                     ((g_regs[R_FIFO_EN] & 0x78u) != 0u));
}

/**
 * Append one byte to the FIFO; a full FIFO drops the oldest byte and sets the overflow flag.
 *
 * @param b Byte.
 * @return None.
 */
static void fifo_put(uint8_t b)
{
    if (g_count == FAKE_FIFO_SIZE) {
        g_head = (uint16_t)((g_head + 1u) % FAKE_FIFO_SIZE);
        g_count--;
        if (g_dropped != 0xFFFFu) { g_dropped++; }
        g_int_status |= 0x10u;          /* FIFO_OFLOW_INT = bit 4 */
    }
    g_fifo[(uint16_t)((g_head + g_count) % FAKE_FIFO_SIZE)] = b;
    g_count++;
}

uint16_t fake_push_bytes(const uint8_t *bytes, uint16_t n)
{
    uint16_t i;
    if (!fake_fifo_active()) { return 0u; }
    for (i = 0u; i < n; i++) { fifo_put(bytes[i]); }
    return n;
}

uint16_t fake_push_samples(uint16_t count)
{
    uint16_t i;
    uint16_t done = 0u;
    uint8_t b[12];
    for (i = 0u; i < count; i++) {
        uint8_t len;
        if (!fake_fifo_active()) { break; }
        len = fake_record_bytes(g_seq, b);        /* 6 bytes accel only (0x08), 12 with the gyros (0x78) */
        (void)fake_push_bytes(b, len);
        g_seq++;
        done++;
    }
    return done;
}

void fake_set_arrivals(uint8_t k, uint16_t total_cap)
{
    g_arr_k = k;
    g_arr_left = total_cap;
}

void fake_drop_bytes(uint16_t n)
{
    if (n > g_count) { n = g_count; }
    g_head = (uint16_t)((g_head + n) % FAKE_FIFO_SIZE);
    g_count = (uint16_t)(g_count - n);
}

void fake_set_int_status(uint8_t v) { g_int_status = v; }
uint16_t fake_next_seq(void) { return g_seq; }
uint16_t fake_fifo_bytes(void) { return g_count; }
uint16_t fake_dropped(void) { return g_dropped; }

uint8_t fake_reg(uint8_t reg)
{
    reg &= 0x7Fu;
    if (reg == R_INT_STATUS) { return g_int_status; }
    if (reg == R_COUNT_H) { return (uint8_t)(g_count >> 8); }
    if (reg == R_COUNT_L) { return (uint8_t)(g_count & 0xFFu); }
    if (reg == R_WHO_AM_I) { return g_who; }
    return g_regs[reg];
}

void fake_clear_log(void)
{
    g_nlog = 0u;
    g_calls = 0u;
}

uint16_t fake_log_count(void) { return g_nlog; }
uint16_t fake_calls(void) { return g_calls; }
const fake_txn_t *fake_log_get(uint16_t i) { return &g_log[i]; }
void fake_nack_all(uint8_t on) { g_nack_all = on; }

void fake_fail_after(uint16_t n)
{
    if (n == 0xFFFFu) {
        g_fail_armed = 0u;
    } else {
        g_fail_armed = 1u;
        g_fail_left = n;
        g_fail_len = 0xFFFFu;
    }
}

void fake_fail_window(uint16_t after, uint16_t len)
{
    g_fail_armed = 1u;
    g_fail_left = after;
    g_fail_len = len;
}

void fake_corrupt_readback(uint8_t reg, uint8_t nth)
{
    g_corrupt_reg = reg;
    g_corrupt_nth = nth;
    g_corrupt_seen = 0u;
}

/**
 * Decide whether this call is accepted (counts it, applies the faults and the address match).
 *
 * @param addr 7-bit address used by the driver.
 * @return 1 if the device ACKs, 0 for a NACK.
 */
static uint8_t admit(uint8_t addr)
{
    uint8_t ok = 1u;
    if (g_calls != 0xFFFFu) { g_calls++; }
    if (g_fail_armed) {
        if (g_fail_left > 0u) {
            g_fail_left--;
        } else if (g_fail_len != 0u) {
            ok = 0u;
            if (g_fail_len != 0xFFFFu) { g_fail_len--; }
        }
    }
    if (g_nack_all) { ok = 0u; }
    if (g_present == 0u || addr != g_present) { ok = 0u; }
    return ok;
}

/**
 * Append a log entry (calls beyond FAKE_LOG_MAX are counted only).
 *
 * @param is_read 1 for a read.
 * @param addr Address used.
 * @param reg Register.
 * @param n Bytes.
 * @param val Value (see fake_txn_t).
 * @param flags FAKE_F_* flags.
 * @return None.
 */
static void log_add(uint8_t is_read, uint8_t addr, uint8_t reg, uint8_t n, uint8_t val,
                    uint8_t flags)
{
    if (g_nlog < FAKE_LOG_MAX) {
        g_log[g_nlog].is_read = is_read;
        g_log[g_nlog].addr = addr;
        g_log[g_nlog].reg = reg;
        g_log[g_nlog].n = n;
        g_log[g_nlog].val = val;
        g_log[g_nlog].flags = flags;
        g_nlog++;
    }
}

/**
 * Produce one byte read from register address a (with its side effects).
 *
 * @param a Register address 0..127.
 * @param popped Set to 1 when a FIFO byte was popped.
 * @return The byte.
 */
static uint8_t read_byte(uint8_t a, uint8_t *popped)
{
    uint8_t v;
    if (a == R_INT_STATUS) {
        v = g_int_status;
        g_int_status = 0u;              /* bits clear when the register is read */
    } else if (a == R_COUNT_H) {
        v = (uint8_t)(g_count >> 8);
    } else if (a == R_COUNT_L) {
        v = (uint8_t)(g_count & 0xFFu);
    } else if (a == R_FIFO_RW) {
        if (g_count == 0u) {
            v = g_last;                 /* empty: the last byte read again */
        } else {
            v = g_fifo[g_head];
            g_head = (uint16_t)((g_head + 1u) % FAKE_FIFO_SIZE);
            g_count--;
            g_last = v;
            *popped = 1u;
        }
    } else if (a == R_WHO_AM_I) {
        v = g_who;
    } else {
        v = g_regs[a];
    }
    if (g_corrupt_reg == a) {
        g_corrupt_seen++;
        if (g_corrupt_seen == g_corrupt_nth) { v ^= 0x01u; }
    }
    return v;
}

int8_t mpu6050_hal_write(uint8_t addr7, uint8_t reg, uint8_t val)
{
    uint8_t r = (uint8_t)(reg & 0x7Fu);
    if (!admit(addr7)) {
        log_add(0u, addr7, reg, 1u, val, FAKE_F_NACK);
        return -1;
    }
    log_add(0u, addr7, reg, 1u, val, 0u);
    if (r == R_INT_STATUS || r == R_COUNT_H || r == R_COUNT_L || r == R_WHO_AM_I) {
        return 0;                       /* read-only registers ignore writes */
    }
    if (r == R_FIFO_RW) {
        return 0;                       /* writes to FIFO_R_W are not modelled */
    }
    if (r == R_USER_CTRL) {
        /* bit 6 FIFO_EN, bit 2 FIFO_RESET: a reset happens only if FIFO_EN is 0 in the value
         * written; bit 2 clears itself, so it never reads back as 1. */
        if ((val & 0x04u) != 0u && (val & 0x40u) == 0u) {
            g_head = 0u;
            g_count = 0u;
        }
        g_regs[r] = (uint8_t)(val & (uint8_t)~0x04u);
        return 0;
    }
    g_regs[r] = val;
    return 0;
}

int8_t mpu6050_hal_read(uint8_t addr7, uint8_t reg, uint8_t *buf, uint8_t n)
{
    uint8_t i;
    uint8_t popped = 0u;
    if (!admit(addr7)) {
        log_add(1u, addr7, reg, n, 0u, FAKE_F_NACK);
        return -1;
    }
    for (i = 0u; i < n; i++) {
        /* auto-increment, except at FIFO_R_W (read_byte pops there and the address stays) */
        uint8_t a = (reg == R_FIFO_RW) ? R_FIFO_RW : (uint8_t)((reg + i) & 0x7Fu);
        buf[i] = read_byte(a, &popped);
    }
    log_add(1u, addr7, reg, n, (n > 0u) ? buf[0] : 0u, 0u);
    if (popped && g_arr_k != 0u && g_arr_left != 0u) {
        uint16_t k = (g_arr_left < g_arr_k) ? g_arr_left : (uint16_t)g_arr_k;
        g_arr_left = (uint16_t)(g_arr_left - k);
        (void)fake_push_samples(k);
    }
    return 0;
}
// [END AI-GENERATED]
