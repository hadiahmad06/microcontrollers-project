<!-- [AI-GENERATED: Claude Code] -->
# GLUE-1R: review of the gesture glue, PIC24 port/board, and the app (main.c)

Reviewer: review-mpu (wrote none of the code). Working for: hadi.
Scope: `firmware/src/gesture.{c,h}`, `gesture_port.h`, `firmware/hal/pic24/{port_pic24.c,board.c,board.h,README.md}`, `firmware/hal/pic24/test/p24_mock.h`, `firmware/app/main_record.c` (committed in 4f229c9), plus the UNCOMMITTED `firmware/app/main.c`, `firmware/README.md` and the new `AI_USAGE.md` row. main.c's uncommitted diff includes the earlier bench-session watchdog / UART_TEST edits, which had never been reviewed; they are covered here.
Reviewed against `docs/agent/hadi/briefs/MPU_spec.md` section 6, AGENTS.md section 7, CONTRACTS C5 Events / C6.1 / C6.2.
Nothing was changed; only this file was written.

## Verdict: APPROVE WITH FIXES (0 blocker, 1 major, 4 minor, 2 nit)

## What was checked, and matched
- gesture.c vs spec section 6: `tap_init` in `gesture_init`; `mpu6050_init` failure of either kind returns -2; `drain_once` uses `mpu6050_drain`; the normal-build `on_sample` calls `tap_feed` on every delivered sample before `trigger_feed` and `capture_push`, sets `GESTURE_EVT_DOUBLE_TAP` in `events`, and reads `capture_state()` after this sample's `capture_push` (and after the window-open reset of `win_events`, so a tap on the opening sample is kept) before latching into `win_events` when CAPTURING or READY. The bring-up `on_sample` also feeds the detector and sets `events`. The click path (`port_take_click_flag`, `lis3dh_read_click`) is gone; `gesture_poll` drains on the INT0 flag, the 50 ms timer or `F_MORE`.
- `events` / `win_events` / `tap` are touched only from the main loop (the port flag is the only ISR-shared value and stays `volatile` with masked read-and-clear), so there is no new ISR hazard.
- port/board: INT1 ISR, flag, PPS mapping and `port_take_click_flag` removed; INT0 on RB7, rising edge (`INT0EP = 0`), priority 5; `CNPU2bits.CN23PUE = 1` weak pull-up commented with its bit; `mpu6050_hal_pic24_init` is called from `board_init`; board.h/README wiring, priorities and checklist updated consistently; `gesture_port.h` correctly says "four functions".
- Course rules: AI markers wrap main.c (lines 1 and 599) and the other files; register writes are commented (`U1BRG = 416` -> 16e6 / (4 * 417) = 9592 baud, correct for BRGH = 1).
- main.c sensor_start: the message buffer is right (21 bytes, WHO digits at indices 17/18, `port_tx_room() >= 21U` guard), the failure prints `NO MPU6050 WHO=0xNN` and blinks code 2 for both modes 2 and 3. Mode 0 keeps `gesture_init() == -2` -> `board_error_blink(2)`.
- Stale LIS3DH references: `grep -ri lis3dh firmware/` outside `firmware/test/gesture` leaves only intentional history (comments saying "was LIS3DH", the "(the old LIS3DH CLICK_THS)" note, README "LIS3DH click timing", the main.c note that the LED flip flags were verified with the LIS3DH). Judged fine.

## Findings

| ID | Severity | file:line | Finding |
|----|----------|-----------|---------|
| F1 | major | firmware/test/gesture/Makefile:2,11; fake_sensor.c:2-5,90,100; fake_sensor.h:3-7; test_gesture.c:5-6 | The gesture suite (the only test of gesture.c) is still written for the LIS3DH: `MODS := lis3dh capture ...` names a source file that no longer exists, `fake_sensor.c` includes `lis3dh_hal.h` and implements `lis3dh_hal_write/read`, and the fake models the LIS3DH 32-deep FIFO and click registers. It cannot build against the swapped `gesture.c` (which now needs `mpu6050.c`, `tap.c` and `mpu6050_hal_*`), so the wiring in spec section 6 (tap first, window latch after `capture_push`, -2 on init failure, INT0-only flag) has no automated test. It is outside the three listed GLUE files, so this may already be a planned ticket (GLUE-1T); it should not be forgotten before the swap is called done. Suggested fix: port `fake_sensor` onto the new `fake_mpu6050` (firmware/test/mpu6050) and add tests for the double-tap latch and the -2 return. |
| F2 | minor | firmware/app/main.c:116, 358-373 (and `sensor_start` 383-397) | `s_sample_ms` is a zero-initialised static that `sensor_start` never sets. The first `sensor_service` call runs a drain right away; if that first drain delivers no sample (the FIFO was started only a few ms earlier) and `board_millis() >= 300`, the watchdog fires a spurious `mpu6050_init` + "REINIT" immediately after boot. Likely when `HC06_SET_115200 = 1` (the HC-06 setup waits for hundreds of ms before the sensor starts); possible otherwise after any long start-up step. Harmless but it re-runs init and prints a misleading line on the bench log. Fix: `s_sample_ms = board_millis();` in `sensor_start` after a successful init. |
| F3 | minor | firmware/app/main.c:49-57 (`HC06_SET_115200` default 1 -> 0), 54-57 (`UART_TEST_9600`), 474-478 | The default of `HC06_SET_115200` was silently changed from 1 to 0 in a bench session, which affects modes 0, 1 and 4 too: on a fresh HC-06 (factory 9600) the firmware now runs UART1 at 115200 and the text/recorder link is garbled until someone passes `-DHC06_SET_115200=1`. Nothing in the file header, firmware/README.md, the HAL README or AI_USAGE explains the change; `UART_TEST_9600` is also undocumented in the header and has no AI_USAGE row. If both macros are set to 1 the baud is changed twice (9600 -> 115200 -> 9600), which is harmless but surprising. Please confirm 0 is intended and say so in the main.c header comment, or restore 1. |
| F4 | minor | AI_USAGE.md:700 (uncommitted row) | The row reads "sensor_service (watchdog) | Re-initialise the LIS3DH after 300 ms without samples ... | 2026-11-18". The watchdog calls `mpu6050_init`, and the code (and its date) is from the 2026-12-02 swap/bench session; the row misstates both. It also duplicates the intent of row 713, which already lists `sensor_service` changes. Course rule: one accurate row per AI-written function. Fix: reword to MPU6050/2026-12-02 or merge into row 713; add rows for the `UART_TEST_9600` / `HC06_SET_115200` edits in `main`. |
| F5 | minor | firmware/src/gesture.c:176-186 (`on_sample`), 296-304 (`drain_once`) | The tap detector keeps its state across a FIFO overflow gap. After an overrun the FIFO was reset and up to 1.7 s of samples are missing; the first sample after the gap can produce a large hp against a stale baseline, and a half-finished tap (TAP1/LATENCY/WINDOW) from before the gap can pair with one after it. The spec says nothing about resets on overrun, so I do not rule it a defect; it is rare (needs 1.7 s without a drain). Open question: should `handle_overrun`/the first sample after a gap `tap_init(&tap)` the detector? |
| F6 | nit | firmware/app/main.c:360-372 | After a watchdog re-init the tap detector (`s_tap`) and `s_tapped` are not reset, so a partial tap from before the sensor reset can pair with one after it. Debug-only code; mention for consistency with F5. |
| F7 | nit | firmware/hal/pic24/test/p24_mock.h:38 | `RPINR0bits` (with `INT1R`) is still declared in the mock but nothing uses it since the PPS line was removed. Dead declaration only. |

## Open questions
1. F5: reset the tap detector when an overrun/bus-error gap is handled? Spec section 6 is silent, so I did not decide.
2. Modes 0 and 4 (gesture library) have no equivalent of the mode 2/3 watchdog. If the MPU6050 resets (the supply dip the bench session saw), `mpu6050_drain` just reports 0 samples forever (FIFO off, no error) and the gesture pipeline goes silently dead. The spec does not ask for a watchdog in `gesture.c`; is that acceptable for the demo, or should it move into the library?
3. Spec section 6 says `tap_feed` is called "first". In the normal build the overrun handler (`handle_overrun`, which only touches capture/trigger) runs before `tap_feed`; this is order-independent, so I treated it as conforming.

## Evidence
- Hosts tests of the sibling modules still pass: tap suite 33217 checks and mpu6050 suite 226293 checks, 0 failures (see TAP-1R, MPU-1R). The gesture suite was not run (F1: it cannot build).
## Resolution (main agent, 2026-12-02)
- F1 resolved before this review landed: GLUE-1T (test-gesture) moved the suite to a fake MPU6050 and software taps and
  was merged; the main agent ran `make test RT_ARGS=--no-sim16` on the real code: 244 checks, 0 failed.
- F2 fixed: `sensor_start` sets `s_sample_ms = board_millis()` after a successful init.
- F3: `HC06_SET_115200` = 0 is the documented default (header: flash it once with 1, then set it back to 0);
  `UART_TEST_9600` is now described in the header block.
- F4 fixed: the AI_USAGE watchdog row now names both sensors, and a row covers UART_TEST_9600 / HC06_SET_115200.
- F5, F6: open question for Hadi (open_questions.md Q8); no change until Hadi decides.
- F7 fixed: the dead `RPINR0bits` mock is removed; `make -C firmware/build check` OK.
- Open question 2 (no watchdog in modes 0 and 4) is open_questions.md Q9.
- After the fixes, XC16 v2.10 compiled `main.c` in APP_MODE 0, 2, 3 and 4 and linked `record.hex`, with
  -Wall -Wextra and no warnings.
<!-- [END AI-GENERATED] -->
