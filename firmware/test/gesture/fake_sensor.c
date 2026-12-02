// [AI-GENERATED: Claude Code]
/* fake_sensor.c - see fake_sensor.h. Fresh MPU6050 model written from the MPU spec (sections 0, 3, 4). */
#include <string.h>
#include "fake_sensor.h"
#include "mpu6050_hal.h"

#define R_FIFO_EN  0x23u
#define R_INT_EN   0x38u
#define R_INT_ST   0x3Au
#define R_USER     0x6Au
#define R_PWR1     0x6Bu
#define R_CNT_H    0x72u
#define R_CNT_L    0x73u
#define R_FIFO_RW  0x74u
#define R_WHO      0x75u
#define DEPTH      1024u
#define NGAP       8u

static struct {
    uint8_t  present, who, corrupt;
    uint8_t  regs[0x80];
    uint8_t  fifo[DEPTH];       /* byte ring */
    uint16_t head, count;
    uint16_t first_seq;         /* seq of the sample that owns the byte at head ... */
    uint8_t  head_off;          /* ... and that byte's offset inside it (0..5); byte i belongs to first_seq + (head_off + i) / 6 */
    uint8_t  last_byte;         /* last byte read from FIFO_R_W (returned again when empty) */
    uint8_t  cnt_lo_latch, cnt_latched;
    bool     int_pulse;
    uint16_t next_seq;
    uint16_t gfirst[NGAP], gcnt[NGAP];
    uint8_t  ngap;
    uint8_t  fail_in;           /* samples still to read out before the bus dies */
    bool     armed, dead;
    uint16_t popped;            /* bytes popped since fs_bus_fail_after */
} F;

void fs_reset(uint8_t present_addr, uint8_t who, uint8_t corrupt_reg)
{
    memset(&F, 0, sizeof F);
    F.present = present_addr;
    F.who = who;
    F.corrupt = corrupt_reg;
    F.regs[R_PWR1] = 0x40u;     /* reset value: SLEEP set */
    F.regs[R_WHO] = who;
}

uint8_t fs_level(void) { return (uint8_t)(F.count / 6u); }
bool fs_take_int(void) { bool b = F.int_pulse; F.int_pulse = false; return b; }
void fs_bus_fail_after(uint8_t n)
{
    F.popped = 0u;
    F.fail_in = n;
    F.armed = (n != 0u);
    F.dead = (n == 0u);
}
void fs_bus_ok(void) { F.armed = false; F.dead = false; F.fail_in = 0u; }
uint16_t fs_next_seq(void) { return F.next_seq; }
uint8_t fs_gap_count(void) { return F.ngap; }
void fs_gap(uint8_t i, uint16_t *first, uint16_t *cnt) { *first = F.gfirst[i]; *cnt = F.gcnt[i]; }

/** Record that sample number seq can no longer be read; merge with the previous range when contiguous. */
static void note_lost(uint16_t seq)
{
    if (F.ngap > 0u && (uint16_t)(F.gfirst[F.ngap - 1u] + F.gcnt[F.ngap - 1u]) == seq) {
        F.gcnt[F.ngap - 1u]++;
    } else if (F.ngap < NGAP) {
        F.gfirst[F.ngap] = seq;
        F.gcnt[F.ngap] = 1u;
        F.ngap++;
    }
}

/** FIFO fills only while awake (PWR_MGMT_1 SLEEP bit 6 = 0), USER_CTRL FIFO_EN bit 6 and FIFO_EN reg ACCEL bit 3. */
static bool fifo_active(void)
{
    return (F.regs[R_PWR1] & 0x40u) == 0u && (F.regs[R_USER] & 0x40u) != 0u && (F.regs[R_FIFO_EN] & 0x08u) != 0u;
}

/** FIFO_RESET: every sample that still has bytes in the FIFO is lost to the reader. */
static void fifo_reset(void)
{
    uint16_t k, n = (uint16_t)((F.count == 0u) ? 0u : (uint16_t)(((uint16_t)F.head_off + F.count - 1u) / 6u + 1u));
    for (k = 0u; k < n; k++) { note_lost((uint16_t)(F.first_seq + k)); }
    F.head = 0u;
    F.count = 0u;
    F.head_off = 0u;
}

void fs_push(const int16_t s[3])
{
    uint8_t a, b;
    if (!fifo_active()) { return; }
    for (a = 0u; a < 3u; a++) {
        /* 12-bit sample << 4 as a 16-bit two's complement word, high byte first */
        uint16_t raw = (uint16_t)((uint16_t)s[a] << 4);
        uint8_t by[2];
        by[0] = (uint8_t)(raw >> 8);
        by[1] = (uint8_t)(raw & 0xFFu);
        for (b = 0u; b < 2u; b++) {
            uint16_t slot;
            if (F.count == DEPTH) {                     /* overflow: oldest byte lost, new byte written */
                F.head = (uint16_t)((F.head + 1u) % DEPTH);
                F.count--;
                F.head_off++;
                if (F.head_off == 6u) { note_lost(F.first_seq); F.first_seq++; F.head_off = 0u; }   /* its last byte went */
                if ((F.regs[R_INT_EN] & 0x10u) != 0u) {
                    if ((F.regs[R_INT_ST] & 0x10u) == 0u) { F.int_pulse = true; }
                    F.regs[R_INT_ST] |= 0x10u;          /* FIFO_OFLOW_INT */
                }
            }
            if (F.count == 0u) { F.first_seq = F.next_seq; F.head_off = 0u; }   /* an empty FIFO restarts at this sample */
            slot = (uint16_t)((F.head + F.count) % DEPTH);
            F.fifo[slot] = by[b];
            F.count++;
        }
    }
    F.next_seq++;
}

/** Write semantics of one register. */
static void reg_write(uint8_t reg, uint8_t val)
{
    reg &= 0x7Fu;
    if (reg == R_WHO || reg == R_INT_ST || reg == R_CNT_H || reg == R_CNT_L || reg == R_FIFO_RW ||
        (reg >= 0x3Bu && reg <= 0x48u)) {
        return;                                         /* read-only / output registers */
    }
    if (reg == R_USER) {
        if ((val & 0x04u) != 0u && (val & 0x40u) == 0u) { fifo_reset(); }   /* FIFO_RESET only while FIFO_EN = 0 */
        F.regs[R_USER] = (uint8_t)(val & (uint8_t)~0x04u);                  /* the reset bit clears itself */
        return;
    }
    F.regs[reg] = val;
}

/** Read one byte at register cur (side effects included). */
static uint8_t reg_read(uint8_t cur)
{
    uint8_t b;
    cur &= 0x7Fu;
    if (cur == R_FIFO_RW) {
        if (F.count != 0u) {
            b = F.fifo[F.head];
            F.head = (uint16_t)((F.head + 1u) % DEPTH);
            F.count--;
            F.head_off++;
            if (F.head_off == 6u) { F.first_seq++; F.head_off = 0u; }
            F.last_byte = b;
            F.popped++;
        } else {
            b = F.last_byte;                            /* empty: the last byte again */
        }
    } else if (cur == R_CNT_H) {
        F.cnt_lo_latch = (uint8_t)(F.count & 0xFFu);    /* reading H latches L */
        F.cnt_latched = 1u;
        b = (uint8_t)(F.count >> 8);
    } else if (cur == R_CNT_L) {
        b = F.cnt_latched ? F.cnt_lo_latch : (uint8_t)(F.count & 0xFFu);
        F.cnt_latched = 0u;
    } else if (cur == R_INT_ST) {
        b = F.regs[R_INT_ST];
        F.regs[R_INT_ST] = 0u;                          /* bits clear on read */
    } else {
        b = F.regs[cur];
    }
    if (cur == F.corrupt) { b ^= 0x01u; }
    return b;
}

int8_t mpu6050_hal_write(uint8_t addr7, uint8_t reg, uint8_t val)
{
    if (addr7 == 0u || addr7 != F.present || F.dead) { return -1; }
    reg_write(reg, val);
    return 0;
}

int8_t mpu6050_hal_read(uint8_t addr7, uint8_t reg, uint8_t *buf, uint8_t n)
{
    uint8_t i, cur = (uint8_t)(reg & 0x7Fu);
    if (addr7 == 0u || addr7 != F.present || F.dead || n == 0u) { return -1; }
    for (i = 0u; i < n; i++) {
        buf[i] = reg_read(cur);
        if (cur != R_FIFO_RW) { cur = (uint8_t)((cur + 1u) & 0x7Fu); }   /* auto-increment, except FIFO_R_W */
    }
    if (F.armed && F.popped >= (uint16_t)(6u * F.fail_in)) { F.dead = true; F.armed = false; }   /* later calls NACK */
    return 0;
}
// [END AI-GENERATED]
