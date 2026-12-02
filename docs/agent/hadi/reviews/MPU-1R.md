<!-- [AI-GENERATED: Claude Code] -->
# MPU-1R: review of the MPU6050 driver

Reviewer: review-mpu (wrote none of the code). Working for: hadi.
Scope: `firmware/src/mpu6050.c`, `mpu6050.h`, `mpu6050_hal.h`, `board_axes.h`, `firmware/hal/pic24/mpu6050_hal_pic24.c`, from `git diff 4f229c9^ 4f229c9 -- firmware/` (branch claude/rgb-led-accelerometer-netlist-5dd65b).
Reviewed against `docs/agent/hadi/briefs/MPU_spec.md` sections 0-4, AGENTS.md section 7, CONTRACTS C0/C1/C6.1.
Nothing was changed; only this file was written.

## Verdict: APPROVE (0 blocker, 0 major, 0 minor, 2 nit)

## What was checked, and matched
- Init: probe 0x68 then 0x69 with one 1-byte WHO_AM_I read; HAL error means next address; a wrong value is stored in `s_who` and probing continues; nothing found returns -2 with no write. Steps 2-14 appear in the spec order with the spec values (0x08, 0x07, 0x00, 0x00, 0x03, 0x09, 0x08, 0x00, 0x10, write 0x04 without read-back, INT_STATUS read ignored, FIFO_EN 0x08, USER_CTRL 0x40). Every failure goes through `init_fail` (one best-effort write PWR_MGMT_1 = 0x40, `s_addr = 0`, returns -3) and init stops at the first failure. No delay anywhere.
- Drain: matches the section 4 pseudocode statement by statement: pointers cleared first, `s_addr == 0` returns -3 with no HAL call, INT_STATUS then a 2-byte FIFO_COUNT burst (high byte first), overflow when bit 4 is set or count >= 1024 (reset 0x00/0x04/0x40, three writes, no read-back, returns 0 with `*overrun = 1`), whole samples only (`count / 6`), stop rule "n == 0 on the first pass, n < 16 on re-reads", bound of 4 bursts with `*more = true`, one 6*k byte read per burst into the 96 B stage, samples delivered in order, count re-read after each burst with `>= 1024` setting `more`, bus error returns -3 (not the count).
- Unpack: `(int16_t)(((uint16_t)H << 8) | L)` then `>> 4`; remap with src > 2 treated as 0, sign other than -1 treated as +1, -2048 negation clamped to 2047. No promotion hazard on a 16-bit `int`: `uint16_t` shifts stay unsigned, `j * 6u` and `k * 6u` are at most 96, the `int16_t` sums are at most 64.
- Register-write comments: every register write in `mpu6050.c` has a comment naming every bit field (PWR_MGMT_1/2, USER_CTRL, FIFO_EN, CONFIG, SMPLRT_DIV, ACCEL_CONFIG, INT_PIN_CFG, INT_ENABLE) and the bit positions agree with [RM]. The HAL comments each I2C control bit it sets.
- Course rules: C99, fixed-width types, no float/double/malloc/blocking delay in the library code (HAL spin loops are bounded), doc comments with purpose/args/return on every public function in the headers and on the static helpers, AI markers wrap every file, AI_USAGE rows exist (lines 701-709, 706 covers the headers).
- No ISR touches the driver (HAL header: main loop only), so the statics need no `volatile`.
- Tests I ran against the real code:
  `cd firmware/test/mpu6050 && make build/test_mpu6050_host IMPL_DIR=.../firmware/src && ./build/test_mpu6050_host` -> `mpu6050 tests: all groups passed (226293 checks)`.

## Findings

| ID | Severity | file:line | Finding |
|----|----------|-----------|---------|
| F1 | nit | firmware/hal/pic24/mpu6050_hal_pic24.c:7 | The header still says "UNVERIFIED: not compiled with XC16; register names from memory." It now compiles with XC16 v2.10 (lead's check), so the first clause is stale. The "never run on hardware" part is still true. Suggested fix: reword to "compiled with XC16 v2.10 -Wall -Wextra clean; not yet run on hardware". |
| F2 | nit | firmware/src/mpu6050.h:60-66 | `mpu6050_drain` says `cb` "must not be NULL" and the code dereferences it unguarded (mpu6050.c:291). This is documented, so it is not a defect; noted only because the tests cover NULL `overrun`/`more` but a NULL `cb` crashes on any non-empty FIFO. Fix, if wanted: a one-line guard returning -3 or documenting the precondition in the HAL tests. |

## Open questions
None for this ticket.
## Resolution (main agent, 2026-12-02)
- F1 fixed: `mpu6050_hal_pic24.c` header now says compiled with XC16 v2.10 (no warnings), not yet bench-run.
- F2 not changed: `cb` must not be NULL by the documented contract (mpu6050.h), the only callers pass a function.
- Re-run after fixes: mpu6050 suite 226293 checks PASS on the real driver (host).
<!-- [END AI-GENERATED] -->
