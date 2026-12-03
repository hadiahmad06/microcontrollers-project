<!-- [AI-GENERATED: Claude Code] -->
# APP_MODE 5: 6-axis IMU test view. Spec for tickets MPU-3 (driver), IMU-1 (fusion), APP5-1 (mode 5 app)

Working for: hadi. Decisions: `docs/human/hadi/DECISIONS.md` 2026-12-02 ("Test mode 5 uses the gyroscope", "Test mode 5
streams all six axes over Bluetooth", "LED matrix powered from 3.3 V"). Contract: `docs/agent/CONTRACTS.md` C0 exception
(bench only; modes 0-4 keep the gyro in standby). Base spec for the driver: `briefs/MPU_spec.md` (sections 1-4, as amended
2026-12-02). This file is pasted verbatim into every subagent brief for these tickets.

Sources: [RM] RM-MPU-6000A-00 Rev 4.0 and [PS] PS-MPU-6000A-00 Rev 3.4 (see MPU_spec.md). Facts used here:
| Fact | Source |
|---|---|
| GYRO_CONFIG (0x1B): XG_ST/YG_ST/ZG_ST bits 7:5, FS_SEL bits 4:3, bits 2:0 reserved; FS_SEL 2 = ±1000 °/s = 32.8 LSB/(°/s) | [RM] 4.4, 4.19 |
| GYRO_XOUT_H..GYRO_ZOUT_L = registers 67..72 (0x43..0x48), 16-bit two's complement, high byte first | [RM] 3, 4.19 |
| FIFO_EN (0x23): TEMP 7, XG 6, YG 5, ZG 4, ACCEL 3, SLV2..0 2:0. Data goes into the FIFO in order of register number (lowest first) | [RM] 4.7, 4.33 |
| PWR_MGMT_1 CLKSEL 1 = PLL with X gyro reference; a gyro reference is "highly recommended" for stability | [RM] 4.30 |
| Gyro zero-rate offset up to ±20 °/s at 25 °C (must be calibrated); ZRO settles to ±1 °/s 30 ms after power-on | [PS] 6.1 |

## 1. Driver additions (MPU-3): `mpu6050.h` / `mpu6050.c`
Existing API and behaviour (accel-only init and drain) are unchanged: same HAL call sequence, same tests.
- `#define MPU6050_IMU_BURST_MAX 8u` (8 records x 12 B = the same 96 B staging buffer).
- `typedef void (*mpu6050_imu_cb)(const int16_t a[3], const int16_t g[3], void *ctx);`
  a = accel in wand frame exactly as section 1 of MPU_spec.md (>> 4, 512 counts/g, [-2048, 2047], remapped).
  g = gyro in wand frame: raw int16 (32.8 LSB/(°/s)), NOT shifted, remapped with the same axis table (src > 2 treated as
  0, sign other than -1 treated as +1, a negated -32768 clamped to 32767).
- `int8_t mpu6050_init_imu(const board_axes_t *axes);` Same 14 steps as MPU_spec.md section 3 with these changes:
  - step 2: verify PWR_MGMT_1 = **0x09** (SLEEP 0, CYCLE 0, TEMP_DIS 1, CLKSEL 001 = PLL with X gyro reference).
  - step 3: verify PWR_MGMT_2 = **0x00** (all accel and gyro axes on).
  - new step 8b, right after step 8: verify GYRO_CONFIG (0x1B) = **0x10** (no self-test, FS_SEL 2 = ±1000 °/s).
  - step 13: verify FIFO_EN = **0x78** (XG, YG, ZG, ACCEL; TEMP off). FIFO record = 12 bytes:
    AXH AXL AYH AYL AZH AZL GXH GXL GYH GYL GZH GZL.
  - Failure handling as in section 3 (one best-effort PWR_MGMT_1 = 0x40, s_addr = 0, ERR_BUS). Clears a pending resync.
- `int16_t mpu6050_drain_imu(mpu6050_imu_cb cb, void *ctx, uint8_t *overrun, bool *more);` Same pseudocode as
  MPU_spec.md section 4 (including the 2026-12-02 resync/reset rule) with: record = 12 bytes, n = count / 12,
  k = min(n, 8), re-read stops when n < 8, at most 8 bursts per call (64 samples). Overflow (FIFO_OFLOW_INT or
  count >= 1024; 1024 is not a multiple of 12) -> reset, *overrun = 1, return 0.
- Mode guard: `mpu6050_drain` after a successful `mpu6050_init_imu`, or `mpu6050_drain_imu` after a successful
  `mpu6050_init`, returns MPU6050_ERR_BUS with no HAL call (the FIFO record size would be wrong).

## 2. Fusion (IMU-1): `firmware/src/imu_fusion.h` / `imu_fusion.c`
Integer-only (no float, no malloc, no blocking), C99, int32_t arithmetic, every intermediate bounded below 2^31.
All divisions below are C99 `/` (truncate toward zero); no right shift of negative values, no left shift of negatives.
```c
#define IMU_CAL_SKIP 20     /* samples ignored after (re)start: gyro settling, hand leaving the board */
#define IMU_CAL_N    64     /* samples averaged for the gyro bias (hold still) */
#define IMU_ALPHA_DIV 64    /* accel correction weight 1/64 per sample (time constant ~0.64 s at 100 Hz) */
#define IMU_G_CLAMP  65535  /* gravity estimate clamp per axis, Q6 counts (2 g) */
#define IMU_D_CLAMP  8192   /* per-sample angle clamp per axis, Q15 rad */
#define IMU_TURN     205887 /* one turn (2*pi) in Q15 rad */
typedef struct {
    int32_t g[3];        /* gravity estimate, accel counts x 64 (Q6): 1 g = 32768 */
    int32_t bias_sum[3]; /* gyro sum during calibration */
    int16_t bias[3];     /* gyro bias, raw counts */
    int32_t heading;     /* rotation about the gravity axis, Q15 rad, in [0, IMU_TURN) */
    uint8_t cal_n;       /* samples seen since (re)start; IMU_CAL_SKIP + IMU_CAL_N = ready */
} imu_t;
typedef struct { int16_t grav[3]; int16_t lin[3]; uint16_t heading; } imu_out_t;
void imu_init(imu_t *m);                                   /* (re)start: zeros everything, cal_n = 0 */
bool imu_feed(imu_t *m, const int16_t a[3], const int16_t w[3], imu_out_t *out);
```
`imu_feed` per sample (a = accel counts, w = raw gyro counts, both wand frame):
1. **Calibration.** If `cal_n < IMU_CAL_SKIP`: cal_n++, return false. Else if `cal_n < IMU_CAL_SKIP + IMU_CAL_N`:
   bias_sum[k] += w[k]; cal_n++; if cal_n now equals IMU_CAL_SKIP + IMU_CAL_N: bias[k] = bias_sum[k] / IMU_CAL_N,
   g[k] = a[k] * 64 clamped to ±IMU_G_CLAMP, heading = 0. Return false (out untouched) on every calibration sample, including the last.
2. **Rate to angle.** wc[k] = w[k] - bias[k] (int32). d[k] = wc[k] * 1429 / 8192, then clamp to ±IMU_D_CLAMP.
   (1 LSB = 1/32.8 °/s; x 0.01 s x pi/180 x 32768 = 0.17436 Q15 rad; 1429/8192 = 0.17444.)
3. **Rotate gravity with the gyro** (old g on the right-hand side for all three):
   c_x = g_y*d_z - g_z*d_y; c_y = g_z*d_x - g_x*d_z; c_z = g_x*d_y - g_y*d_x; g[k] += c[k] / 32768.
   (A world-fixed vector seen from the rotating body changes by v x omega dt.)
4. **Accel correction.** g[k] += (a[k]*64 - g[k]) / IMU_ALPHA_DIV; then clamp g[k] to ±IMU_G_CLAMP.
5. **Heading.** p = (d_x*g_x + d_y*g_y + d_z*g_z) / 32768, using d from step 2 and g after step 4.
   heading += p; if heading < 0: heading += IMU_TURN; if heading >= IMU_TURN: heading -= IMU_TURN.
6. **Outputs.** out->grav[k] = g[k] / 64; out->lin[k] = a[k] - g[k] / 64 (bounded by ±4095);
   out->heading = (uint16_t)(((uint32_t)heading * 20860u) >> 16) (one turn = 0..65535). Return true.
Bounds: |g| <= 65535, |d| <= 8192, so each product <= 5.37e8 and each cross or dot sum <= 1.61e9 < 2^31.
Meaning: grav = gyro-stabilised gravity ("which way is down", not fooled by shaking); lin = acceleration with gravity
removed (zero at rest, follows pushes); heading = turn about the vertical since the last (re)start (drifts slowly).

## 3. Mode 5 app (APP5-1): `firmware/app/main.c`
- Start: `sensor_start()` (shared with modes 2/3; in mode 5: tap_init, imu_init, mpu6050_init_imu); on failure "NO MPU6050 WHO=0xNN\r\n" and
  board_error_blink(2) (as modes 2/3). Then queue one header line "MODE5 ax,ay,az(512/g),gx,gy,gz(32.8/dps)\r\n".
- Drain every **10 ms** (or at once on the INT0 flag), loop while `more`: the 128 B TX ring holds about 2 lines.
  Watchdog as modes 2/3 (300 ms without a sample -> mpu6050_init_imu, "REINIT"/"REINIT FAIL").
- Per sample (callback): tap_feed(a) (double tap as before), imu_feed, and one UART line
  "ax,ay,az,gx,gy,gz\r\n" (decimal, a in counts, g raw counts, wand frame, before bias removal) if the ring has room.
- Double tap: "TAP\r\n", imu_init (re-calibrate bias, heading back to 0; hold still ~0.85 s), 300 ms white flash.
- Display at ~25 fps (40 ms), using the LED_SWAP_XY / LED_FLIP_X / LED_FLIP_Y screen mapping of mode 3 for X/Y:
  - calibrating: dim white centre 2x2 (hold still).
  - **green dot = gravity** (grav x/y): centre 3.5 px + grav / 512 x 2.5 px, clamped to the inner 6x6 (px 1..6),
    drawn anti-aliased over the 2x2 pixels around the point. Tilt = marble rolls downhill; shaking does not move it.
  - **red dot = linear acceleration** (lin x/y): centre + (-lin) / 256 x 2.5 px (0.5 g reaches the inner edge), same
    clamp and drawing, shown only when max(|lin x|, |lin y|) >= 40 counts (~0.08 g). Gravity is already removed.
    lin is negated because the shared mapping is marble style (a push makes mode 3's blob lag behind): negated, the
    red dot points the way the board is pushed. (Amended 2026-12-02 during APP5-1.)
  - **cyan pixel = heading**: one pixel on the 28-pixel border, index = (4 + heading x 28 / 65536) mod 28 counted
    clockwise from the top-left corner (index 4 = top row, column 4); `MODE5_HEADING_REVERSE` 1 counts the other way.
    Turning the board flat on a table, the pixel should keep pointing at the same spot in the room (bench-tune the macro).
  - Colours add where dots overlap, saturating at 255 per channel in the framebuffer; display_render then scales
    every channel by DISPLAY_CAP / 255 (32/255 by default) as in every other mode. (Amended 2026-12-02 during APP5-1:
    the existing cap already keeps the 3.3 V matrix current low.)
<!-- [END AI-GENERATED] -->
