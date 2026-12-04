# TODO (deferred fixes, Hadi)

Things we agreed to fix later. Big fixes, not blockers for bench testing.

- [x] **T-1: click without INT2** (2026-11-18). Closed 2026-12-02 by the MPU6050 swap: there is no click interrupt any more;
  the double tap is detected in software (`firmware/src/tap.c`), the RB12 → INT1 PPS mapping and the INT1 ISR are gone.
  Original note: the Adafruit LIS3DH breakout has no INT2 pin (CONTRACTS.md C6.1).
  - `firmware/src/lis3dh.c`: write CTRL_REG6 = 0x00 instead of 0x80 (click on INT2 → off).
  - Read `CLICK_SRC` (`lis3dh_read_click()`) on every FIFO drain instead of waiting for `port_take_click_flag()`.
  - `firmware/hal/pic24/board.c` / `port_pic24.c`: drop the RB12 → INT1 PPS mapping and the INT1 ISR (RB12 is spare).
  - Update host tests in `firmware/test/lis3dh/` (fake sensor expects 0x80).
  - Until done: harmless on the breadboard (INT2 simply isn't connected; no click events arrive).
- [ ] **T-2: WS2812 driver is a debug version** (2026-11-18). `firmware/hal/pic24/ws2812_pic24.c` masks interrupts
  for the whole frame (~2 ms) and is timed with C NOP padding, not the C6.3 cycle-counted 4-LED-chunk asm. Scope it, then
  replace per C6.3 before UART RX matters.
- [ ] **T-3: `main.c` debug modes skipped test + review tickets** (2026-11-18, written in a hurry for bench testing).
- [ ] **T-4: MPU6050 bench checks** (2026-12-02, after the LIS3DH → MPU6050 swap, sprint 8).
  - SEN0142 pin order: the DFRobot wiki does not list it. Check the silkscreen against the KiCad header J5
    (assumed VCC, GND, SCL, SDA, XDA, XCL, AD0, INT) and fix the schematic if it differs.
  - Pull-ups: measure SDA/SCL to VCC on the unpowered SEN0142; drop R1/R2 if the parallel value falls under ~1 kΩ.
  - Mode 2: expect "x,y,z" at 100 Hz, about +512 on the axis pointing up. "NO MPU6050 WHO=0xNN" means no chip
    (00) or a clone (70/72/98: tell the agent, the driver accepts only 0x68).
  - Tilt test (BENCH C-8): fix `BOARD_AXES` in `firmware/src/board_axes.h` and mode 3's `LED_SWAP_XY` (set first if the axes are crossed) and `LED_FLIP_X/Y`.
  - Double tap: tune `TAP_THS` (768 = 1.5 g) on the real board with modes 2/3 (prints "TAP").
  - Training data: the MPU6050 is noisier (400 vs 220 µg/√Hz) and filters differently; re-record a check set
    before trusting a model trained on LIS3DH recordings.
  - Run the sim16 halves of `test/mpu6050`, `test/tap`, `test/gesture` on Linux (no avr-gcc/simavr on the Mac).
  - Mode 5 (sprint 9, default APP_MODE since 2026-12-02): hold still until the white centre goes; green dot must roll
    downhill like mode 3 (it shares LED_SWAP_XY / FLIP flags); a push must make the red dot point the way you push;
    spin flat on the table: the cyan pixel should stay pointed at the room, else set `MODE5_HEADING_REVERSE 1`.
    Check the UART shows six numbers at 100 Hz with gx,gy,gz near 0 at rest (|g| < ~650 = 20 °/s ZRO).
    Set APP_MODE back to 0 or 3 when done.
