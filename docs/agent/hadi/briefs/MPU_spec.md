<!-- [AI-GENERATED: Claude Code] -->
# MPU6050 swap: spec for tickets MPU-1 (driver), TAP-1 (software double tap), GLUE-1 (integration)

Working for: hadi. Decision: `docs/human/hadi/DECISIONS.md` 2026-12-02 ("Make the swap. fully"; "Software detector";
board "SEN0142"). Contract: `docs/agent/CONTRACTS.md` C0, C1, C5 Events, C6.1, C6.2 as updated 2026-12-02.
This file is pasted verbatim into every subagent brief for these tickets.

Sources (read 2026-12-02, text extracted with pdftotext):
- **[PS]** InvenSense *MPU-6000 and MPU-6050 Product Specification*, PS-MPU-6000A-00 Rev 3.4 (08/19/2013),
  copy at https://components101.com/sites/default/files/component_datasheet/MPU6050-DataSheet.pdf
- **[RM]** InvenSense *MPU-6000 and MPU-6050 Register Map and Descriptions*, RM-MPU-6000A-00 Rev 4.0 (03/09/2012),
  copy at https://cdiweb.com/datasheets/invensense/RM-MPU-6000A.pdf (Rev 4.2 not obtained; the official TDK links
  return an HTML page).

## 0. Facts used (each checked in the source named)
| Fact | Source |
|---|---|
| I2C address 0x68 (AD0 = 0) / 0x69 (AD0 = 1); 400 kHz; burst reads and writes auto-increment the register address (no flag bit in the address) | [PS] §6.4 table, §9.3 |
| WHO_AM_I (0x75) reads 0x68; AD0 is not reflected | [RM] §4.34 |
| Reset value 0x00 for every register except PWR_MGMT_1 (0x6B) = 0x40 (SLEEP) and WHO_AM_I = 0x68 | [RM] §3 |
| Sample Rate = Gyro Output Rate / (1 + SMPLRT_DIV); Gyro Output Rate = 1 kHz when DLPF_CFG = 1..6; accel output 1 kHz | [RM] §4.2 |
| DLPF_CFG = 3: accel bandwidth 44 Hz, delay 4.9 ms | [RM] §4.3 |
| ACCEL_CONFIG AFS_SEL (bits 4:3) = 1 → ±4 g; 8192 LSB/g | [RM] §4.5, [PS] §6.2 |
| FIFO_EN (0x23) bit 3 ACCEL_FIFO_EN loads ACCEL_XOUT_H..ACCEL_ZOUT_L (registers 59..64) at the Sample Rate; data goes into the FIFO in register order (high byte first) | [RM] §4.7, §4.33 |
| FIFO is 1024 bytes; FIFO_COUNT (0x72 H, 0x73 L) = bytes in the FIFO, must be read high byte first | [PS] §7.17, [RM] §4.32 |
| On overflow the oldest data is lost, new data is written, FIFO_OFLOW_INT is set | [RM] §4.33 |
| Reading FIFO_R_W (0x74) while empty returns the last byte read again | [RM] §4.33 |
| INT_STATUS (0x3A) bits clear when the register is read; FIFO_OFLOW_INT = bit 4 | [RM] §4.17 |
| INT_ENABLE (0x38) FIFO_OFLOW_EN = bit 4 | [RM] §4.16 |
| INT_PIN_CFG (0x37) = 0x00: INT active high, push-pull, 50 µs pulse, status cleared only by reading INT_STATUS | [RM] §4.15 |
| USER_CTRL (0x6A): FIFO_EN bit 6; FIFO_RESET bit 2 resets the FIFO only while FIFO_EN = 0 and clears itself | [RM] §4.29 |
| PWR_MGMT_1: SLEEP bit 6, TEMP_DIS bit 3, CLKSEL 2:0 (0 = internal 8 MHz); gyros may be off when the internal oscillator is the clock | [RM] §4.30 |
| PWR_MGMT_2: STBY_XG/YG/ZG = bits 2/1/0 | [RM] §4.31 |
| Accel-only current 500 µA; noise 400 µg/√Hz; zero-g ±50 mg (X, Y), ±80 mg (Z); VDD 2.375-3.46 V | [PS] §6.2, §6.3 |

## 1. Sample format (C1.1, unchanged numbers)
Each FIFO sample is 6 bytes: XH, XL, YH, YL, ZH, ZL. Per axis:
`int16_t raw = (int16_t)(((uint16_t)H << 8) | L); int16_t v = (int16_t)(raw >> 4);` (arithmetic shift).
At ±4 g, 8192 LSB/g >> 4 = **512 counts per g**, v in [-2048, 2047], exactly the C1.1 range and scale.
Then the axis remap of C1.3 (unchanged): wand axis k = sign[k] * v[src[k]]; src > 2 is treated as 0; sign other than -1
is treated as +1; a negated -2048 is clamped to 2047.

## 2. Files and API (MPU-1)
- `firmware/src/board_axes.h`: `typedef struct { uint8_t src[3]; int8_t sign[3]; } board_axes_t;`
  `#define BOARD_AXES { {0u, 1u, 2u}, {1, 1, 1} }` (identity until the tilt test, BENCH C-8).
- `firmware/src/mpu6050_hal.h` (the only hardware dependency of mpu6050.c):
  - `int8_t mpu6050_hal_write(uint8_t addr7, uint8_t reg, uint8_t val);` 0 = ok, < 0 = bus error or NACK.
  - `int8_t mpu6050_hal_read(uint8_t addr7, uint8_t reg, uint8_t *buf, uint8_t n);` n >= 1 bytes starting at reg,
    0 = ok, < 0 = error. The device auto-increments the register address, except at FIFO_R_W (0x74), where every
    byte comes from the FIFO.
- `firmware/src/mpu6050.h` / `mpu6050.c`:
  - `MPU6050_OK 0`, `MPU6050_ERR_SENSOR (-2)`, `MPU6050_ERR_BUS (-3)`, `MPU6050_BURST_MAX 16u`.
  - `typedef void (*mpu6050_sample_cb)(const int16_t s[3], void *ctx);`
  - `int8_t mpu6050_init(const board_axes_t *axes);` (axes NULL = identity; kept by pointer)
  - `uint8_t mpu6050_address(void);` 0x68 or 0x69 after a successful init, else 0.
  - `uint8_t mpu6050_who_am_i(void);` the WHO_AM_I byte of the last successful probe read during the last init
    (0 if no address answered). For bench diagnostics of clone chips (they answer 0x70, 0x72 or 0x98).
  - `void mpu6050_unpack(const uint8_t raw[6], const board_axes_t *axes, int16_t out[3]);` §1.
  - `int16_t mpu6050_drain(mpu6050_sample_cb cb, void *ctx, uint8_t *overrun, bool *more);` §4.

## 3. Init (exact order; every "verify" = write, then read 1 byte back and compare)
1. `s_addr = 0`. Probe 0x68, then 0x69: one 1-byte read of WHO_AM_I (0x75). HAL error = nobody there, try the next.
   Value 0x68 = found (stop probing). Any other value: remember it for `mpu6050_who_am_i()`, try the next address.
   None found → return `MPU6050_ERR_SENSOR` (no write is made).
2. verify PWR_MGMT_1 (0x6B) = **0x08**: DEVICE_RESET 0, SLEEP 0 (wake), CYCLE 0, TEMP_DIS 1, CLKSEL 000 (8 MHz internal).
3. verify PWR_MGMT_2 (0x6C) = **0x07**: LP_WAKE_CTRL 00, accel X/Y/Z on, gyro X/Y/Z standby.
4. verify USER_CTRL (0x6A) = **0x00**: FIFO off (required before FIFO_RESET), I2C master off, I2C_IF_DIS 0.
5. verify FIFO_EN (0x23) = **0x00**.
6. verify CONFIG (0x1A) = **0x03**: EXT_SYNC_SET 000 (FSYNC off), DLPF_CFG 3 (accel 44 Hz, 4.9 ms).
7. verify SMPLRT_DIV (0x19) = **0x09**: 1 kHz / (1 + 9) = 100 Hz.
8. verify ACCEL_CONFIG (0x1C) = **0x08**: no self-test, AFS_SEL 01 (±4 g).
9. verify INT_PIN_CFG (0x37) = **0x00**: INT active high, push-pull, 50 µs pulse, INT_RD_CLEAR 0, FSYNC off, bypass off.
10. verify INT_ENABLE (0x38) = **0x10**: FIFO_OFLOW_EN only (the INT pin pulses on a FIFO overflow).
11. write USER_CTRL (0x6A) = **0x04** (FIFO_RESET), **no read-back** (the bit clears itself).
12. read INT_STATUS (0x3A), 1 byte, value ignored (clears a stale FIFO_OFLOW_INT).
13. verify FIFO_EN (0x23) = **0x08**: ACCEL_FIFO_EN only.
14. verify USER_CTRL (0x6A) = **0x40**: FIFO_EN (the FIFO starts filling at 100 Hz). Return `MPU6050_OK`.
- Any failure in steps 2-14 (HAL error or read-back mismatch): make **one** best-effort write PWR_MGMT_1 = **0x40**
  (sleep; result ignored), set `s_addr = 0`, return `MPU6050_ERR_BUS`. Init stops at the first failure.
- No blocking delay anywhere (no DEVICE_RESET, it needs a 100 ms wait). Samples from the first ~30 ms after wake may be
  settling; the trigger's warm-up covers it.

## 4. Drain (C1.4, C1.6, C1.10)
```
*overrun = 0 and *more = false (when the pointers are not NULL)
if s_addr == 0: return MPU6050_ERR_BUS        (no HAL call at all)
if s_resync:                                  (amended 2026-12-02; init clears s_resync)
    *overrun = 1
    FIFO reset (three writes; error -> return ERR_BUS, s_resync stays true)
    s_resync = false; return 0                (no INT_STATUS or FIFO_COUNT read on this call)
read INT_STATUS (0x3A, 1 byte)                (HAL error -> return MPU6050_ERR_BUS)
read FIFO_COUNT (0x72, 2-byte burst: H then L; count = H*256 + L)   (error -> ERR_BUS)
if (INT_STATUS bit 4 FIFO_OFLOW_INT is set) or count >= 1024:
    *overrun = 1
    FIFO reset: write USER_CTRL = 0x00, then 0x04, then 0x40 (three writes, no read-back; error -> ERR_BUS)
    return 0                                  (1024 is not a multiple of 6: what is left is misaligned, drop it all)
n = count / 6                                 (whole samples only; a partial sample stays for the next drain)
total = 0; bursts = 0; first = true
loop:
    if first:  stop when n == 0
    else:      stop when n < 16
    if bursts == 4: *more = true; stop        (at most 4 bursts = 64 samples per call)
    k = min(n, 16)
    one HAL read of 6*k bytes from FIFO_R_W (0x74) into the 96 B staging buffer
        error -> *overrun = 1; FIFO reset (USER_CTRL 0x00, 0x04, 0x40); if the reset fails, s_resync = true;
                 return ERR_BUS                (amended 2026-12-02: a part-read leaves the FIFO misaligned)
    unpack each 6-byte group in order and call cb(sample, ctx) once per sample, strictly in order
    total += k; bursts += 1; first = false
    re-read FIFO_COUNT (2-byte burst at 0x72) (error -> return ERR_BUS)
    if count >= 1024: *more = true; stop      (overflow during the drain: the next call sees FIFO_OFLOW_INT)
    n = count / 6
return total
```
Samples delivered before a bus error stay delivered (the caller already processed them); the return value is then
`MPU6050_ERR_BUS`, not the count.

## 5. Software double tap (TAP-1): `firmware/src/tap.h` / `tap.c`
Mirrors the LIS3DH click engine it replaces (old C6.1 start values: 1.5 g threshold, TIME_LIMIT 40 ms,
TIME_LATENCY 160 ms, TIME_WINDOW 480 ms), on wand-frame samples at 100 Hz (1 sample = 10 ms).
```c
#ifndef TAP_THS
#define TAP_THS     768   /* high-passed counts: 1.5 g at 512 counts/g */
#endif
#ifndef TAP_LIMIT
#define TAP_LIMIT   4     /* a tap is at most this many consecutive samples at/above TAP_THS (40 ms) */
#endif
#ifndef TAP_LATENCY
#define TAP_LATENCY 16    /* samples ignored after the first tap ends (160 ms) */
#endif
#ifndef TAP_WINDOW
#define TAP_WINDOW  48    /* samples after the latency in which the second tap must start (480 ms) */
#endif
typedef struct { int16_t base[3]; uint8_t state; uint8_t cnt; uint8_t timer; uint8_t primed; } tap_t;
void tap_init(tap_t *t);                          /* state IDLE, not primed */
bool tap_feed(tap_t *t, const int16_t s[3]);      /* true on the sample that completes a double tap */
```
Per sample s (each axis in [-2048, 2047]):
1. If not primed: base[a] = s[a] for every axis, primed = 1 (so hp = 0 on this first sample).
2. For each axis: `hp[a] = s[a] - base[a]` (int16, |hp| <= 4095), then `base[a] = base[a] + hp[a] / 8`
   (C99 `/`, truncates toward zero). hp uses the base from **before** this update.
3. `mag = max(|hp[0]|, |hp[1]|, |hp[2]|)`; `above = (mag >= TAP_THS)`.
4. State machine (each sample takes exactly one transition; `timer` and `cnt` are uint8):
   - **IDLE**: if above: state = TAP1, cnt = 1.
   - **TAP1**: if above: cnt += 1; if cnt > TAP_LIMIT: state = QUIET. Else (below): state = LATENCY, timer = 0.
   - **LATENCY**: timer += 1; if timer >= TAP_LATENCY: state = WINDOW, timer = 0. (above/below ignored)
   - **WINDOW**: if above: state = TAP2, cnt = 1. Else: timer += 1; if timer >= TAP_WINDOW: state = IDLE.
   - **TAP2**: if above: cnt += 1; if cnt > TAP_LIMIT: state = QUIET. Else (below): state = IDLE, **return true**.
   - **QUIET** (too long to be a tap, e.g. a gesture swing): if not above: state = IDLE.
   Every other case returns false.
- Consequences (for test design): a single spike of 1..4 samples is one tap; 5 or more consecutive samples above is no
  tap; the second tap's first above-threshold sample must come 17..64 samples after the first tap's first
  below-threshold sample b0 (b0 enters LATENCY with timer 0; b1..b16 count it to 16, so b16 enters WINDOW; b17..b64
  are the 48 WINDOW samples, and an above sample is checked before the timer counts).

## 6. Integration (GLUE-1)
- `gesture.c`: uses `mpu6050_init/drain` in place of `lis3dh_*`; owns one `tap_t`, `tap_init` in `gesture_init`;
  `on_sample` (both builds) calls `tap_feed` on every delivered sample **first** (before the trigger and capture);
  a `true` result sets `GESTURE_EVT_DOUBLE_TAP` in the events mask, and in the normal build also in the per-window
  latch when `capture_state()` (read **after** this sample's `capture_push`) is CAPTURING or READY.
  The old click path (`port_take_click_flag` + `lis3dh_read_click`) is removed.
- `gesture_port.h`: `port_take_click_flag` is removed. `port_take_fifo_flag` = INT0 fired (MPU6050 INT pulse:
  FIFO overflow); `gesture_poll` still drains on it, on the 50 ms timer, or when the last drain said `more`.
- `gesture_init` returns -2 when `mpu6050_init` fails (either error).
- PIC24 HAL: `mpu6050_hal_pic24.c` (renamed from `lis3dh_hal_pic24.c`, same I2C1 code); INT1/RB12 click path removed
  (RB12 spare; no PPS for INT1); INT0 on RB7 = MPU6050 INT, rising edge, priority 5.
<!-- [END AI-GENERATED] -->
