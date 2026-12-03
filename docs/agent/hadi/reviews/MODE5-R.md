<!-- [AI-GENERATED: Claude Code] -->
# MODE5-R: review of MPU-3, IMU-1, APP5-1

Reviewer: review-mode5 (working for hadi). Date: 2026-12-02. Scope: uncommitted tree (`mpu6050.c/.h`, `imu_fusion.c/.h`,
`firmware/app/main.c`, `mplab-final-project.X` imu_fusion entries). Spec: `briefs/MODE5_spec.md`.

## Verdict: approve with fixes

No blocker, no major. Two minors and a handful of nits, none needs a re-test of the driver.

## What I checked and ran
- `cc -std=c99 -Wall -Wextra -Wconversion -pedantic -c imu_fusion.c`: clean.
- Existing `test_mpu6050.c` + fake, built out-of-tree against the modified `mpu6050.c` with `-Werror`: "all groups passed (226409 checks)", sim16 exit 0.
  So the accel-only path is unchanged in behaviour. The fake has no 12-byte/gyro support, so the IMU path of the driver is
  NOT covered by any test (tester ticket; see "not checked").
- `git diff mpu6050.c`: accel-only HAL call sequence is identical (same registers, same order, same verify values 0x08 / 0x07 / 0x08 / 0x08, FIFO_EN 0x08).
  IMU path: 0x09, 0x00, GYRO_CONFIG 0x10 right after ACCEL_CONFIG (step 8b), FIFO_EN 0x78. Matches spec. Record order
  (accel 0x3B..0x40, gyro 0x43..0x48, TEMP off) is correct. Every register write is commented bit by bit.
- imu_fusion host fuzz under UBSan (`-fsanitize=undefined -fno-sanitize-recover`): 2,000,000 random samples (a in [-2048,2047],
  w full int16 incl. +/-32767/-32768 extremes, random bias incl. extreme): no signed overflow, |g| <= 65535 held, heading
  always in [0, IMU_TURN), max |lin| seen 3071 (spec bound 4095 holds). Extreme-bias run also clean.
- Functional: constant +1000 counts yaw for 10 s gives heading 55383 (ideal 55501, -0.2 %, scale 1429/8192 + truncation);
  -1000 counts gives 10149 (ideal 10035); 3 deg/s for 60 s gives 32466 (ideal 33301, -2.5 %, truncation); 10 min at rest with +/-3 count noise: heading stays 0 (see M2);
  tilt to (512,0,0) converges (grav 506,0,5 after 3 s, 0.64 s time constant).
- Bound claims: the spec's 5.37e8 per product holds (65535*8192). Cross-product sums are two products (<= 1.07e9), the dot sum is three
  (<= 1.61e9 < 2^31). Step 3 can push g to 65535+32768 before step 4 re-clamps; still far from overflow. `wc*1429 <= 9.4e7`, `a*64 <= 131008`,
  `heading*20860u` max 205886*20860 = 4,294,781,960 < 2^32 (tight, OK), result max 65532.
- 16-bit int: `r*w` in dot_draw max 255*256 = 65280 (fits unsigned 16); weights sum to 256 for any fx, fy in 0..15 ((16-fx)(16-fy)+fx(16-fy)+(16-fx)fy+fx*fy);
  x0,y0 in 1..6 and a nonzero weight at index 7 only if cx < 96, so indices stay 0..7. IMU_G_CLAMP/IMU_TURN decimal literals promote to long. `(uint16_t)raw<<8` is fine
  (unsigned 16). fmt_i16 handles -32768. `line[44]` holds the 43-byte worst case.
- border_px: idx 0..6 top (0..6), 7..13 right col 7 rows 0..6, 14..20 bottom row 7 cols 7..1, 21..27 left col 0 rows 7..1: 28 distinct pixels, all corners covered. h = heading*28>>16 in 0..27; (4+h)%28 and (4+28-h)%28 never underflow.
- Mapping vs mode 3: mode 3 uses `56 + s*16/125` then swap/flip; mode 5 `56 + v*40/512` through the same swap/flip: same direction convention. Red is negated as specified.
- Sign checks: step 3 `g x d` is the correct rotation of a world-fixed vector into a body rotating by d (body +x rotation raises g_y, as expected). Heading `d . g` increases for a CCW turn seen from above (g = up). Whether the pixel then stays fixed in the room depends on the matrix handedness, hence MODE5_HEADING_REVERSE (bench item).
- UART budget: worst line 43 B x 100 Hz = 4.3 kB/s = 37 % of 11.5 kB/s at 115200 (typical 30..35 B: ~28 %). Ring usable size is 127 B (`(tail-head-1) & mask`), so 2 worst-case lines or ~3 typical ones queue. A 10 ms drain delivers 1 (sometimes 2) samples. Lines are all-or-nothing, so overflow drops whole lines, never half a line.
- Modes 0-4: all mode 5 code is under `#if APP_MODE == 5`; `s_last`/`on_sample` are kept for 2/3; SENSOR_PERIOD_MS = 50 for 2/3; LED_* macros moved out of the mode 3 block but are unused in mode 2. Behaviour of modes 0-4 is unchanged except through the LED_SWAP_XY/FLIP_X defaults (Hadi's bench edit, not flagged) which now also reach mode 3.
- Build files: `imu_fusion.c/.h` present in both `configurations.xml` locations; both Makefile-default.mk rule sets (debug and release) cloned from tap.c incl. the flags hash, and the file is in SOURCEFILES/OBJECTFILES/POSSIBLE_DEPFILES. Fine.
- Course rules: AI markers present in all touched files; AI_USAGE.md has rows for every new function; public functions have purpose/args/return doc comments; no float/double/malloc/blocking waits; fixed-width types used.

## Findings

### Minor
- **M1. `firmware/app/main.c` sensor_service (~line 627-640), REINIT path does not restart the filter.** After a sensor reset the gyro zero-rate offset and the PLL start over (spec facts: ZRO settles 30 ms after power-on, up to +/-20 deg/s raw), but `s_imu` keeps the old bias, old gravity and heading. Scenario: supply dip, "REINIT" prints, then the heading pixel creeps/jumps at up to the full ZRO error until the next double tap. Fix: in mode 5, call `imu_restart()` when the re-init succeeds (e.g. return a flag, or `#if APP_MODE == 5 imu_restart(); #endif` inside the `if (ok ...)` branch). Spec does not require it, so approve-with-fix rather than a defect.
- **M2. `firmware/src/imu_fusion.c:64, 72, 82` truncation dead zone (spec-mandated, informational).** Per-sample d = wc*1429/8192 truncates toward zero, so |wc| <= 5 counts (0.15 deg/s) is dropped entirely and slow turns are under-read (3 deg/s over 60 s read 2.5 % low). This is the spec's own arithmetic; it helps drift at rest (10 min noise run: zero drift) and costs a little accuracy at slow rates. No change needed; mention in the bench notes so a slow-turn heading error is not mistaken for a bug.

### Nit
- **N1. `main.c` px_add (~line 336): `uint8_t cur[3]` is uninitialised.** `display_get` leaves it untouched for out-of-range row/col (documented). All current callers are in 0..7 (verified above), so no live bug, but `cur[3] = {0,0,0}` costs nothing and removes the trap.
- **N2. `main.c` ~line 585 comment: "128-byte TX ring holds only about 3 six-axis lines".** Usable room is 127 B = 2 worst-case (43 B) lines, 3 typical. The spec says "about 2". Reword.
- **N3. `main.c:602, 643`: doc comments 147 and 155 columns** (file otherwise wraps at 120). Also the sensor_service comment still says "tap detector in on_sample" (mode 5 uses on_imu). Reflow.
- **N4. `main.c` ~line 138 ORIENTATION comment** still says "Bench-verified 2026-11-18 with LED_FLIP_X = 0, LED_FLIP_Y = 1" while the defaults are now SWAP 1, FLIP_X 1. Values are Hadi's; only the comment is stale. Add a line saying the defaults were re-benched on 2026-12-02 (if true).
- **N5. `main.c`: double blank line before `#if APP_MODE == 5`** (line ~304).
- **N6. Dropped UART lines are silent.** If the ring lacks room the line vanishes with no counter or marker, so a logger cannot tell a drop from a missed sample. Optional: count drops and print one "DROP n" line when room returns. Not in the spec; skip unless the Bluetooth logging is used for quantitative checks.

## Not checked / limits
- XC16 not run (per brief). Hardware behaviours (heading direction, red-dot direction, 100 Hz FIFO cadence, I2C drain duration of roughly 0.75 ms per 10 ms by my estimate at 394 kHz) are unverified; they are bench items.
- No driver test exercises `mpu6050_init_imu` / `mpu6050_drain_imu` / the mode guard / `unpack_gyro` (fake_mpu6050 has no gyro registers; `firmware/test/imu/` holds only `imu_ref.py` and a stand-in). I read the code paths: mode guard returns BUS before any HAL call; `init_fail` clears `s_mode`; re-read stops when n < 8; burst <= 96 B; overflow/resync rules shared with the accel path. A fake extension plus 16-bit-int (sim16) run of `imu_fusion.c` is still advisable before calling MPU-3/IMU-1 done.
- Heading direction relative to the physical matrix cannot be settled on paper (open question below).

## Open questions
1. Should a successful REINIT restart the filter in mode 5 (M1)? Suggested yes.
2. Do you want a drop counter on the stream (N6) or is a best-effort log fine?

## Resolutions (main agent, 2026-12-03)
- M1: fixed. sensor_service calls imu_restart() after a successful REINIT in mode 5.
- M2: no change (spec arithmetic). Noted as a bench item: slow turns read ~2.5 % low, rates under ~0.15 deg/s are dropped.
- N1: fixed (`cur` initialised). N2: fixed ("2 worst-case lines"). N3: fixed (lines wrapped, comment names on_sample/on_imu).
  N4: fixed (comment records the re-tuned defaults). N5: fixed.
- N6 / open question 2 (UART drop counter): not done; left for Hadi to ask for if the bench stream shows gaps.
- "Not checked" (driver imu paths untested): covered by MPU-3T (in progress); fusion by IMU-1T (in progress).
<!-- [END AI-GENERATED] -->
