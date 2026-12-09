<!-- [AI-GENERATED: Claude Code] -->
# C8: Gravity-aligned gesture frame (gyro in the gesture pipeline)

> **Superseded 2026-12-08:** Hadi adopted the idea without a team round; the implemented design is `docs/agent/CONTRACTS.md` C8
> (frame follows the tip while still, held by the gyro while moving; no ring replay, no 6-axis stream). Kept for history.

> Proposal for `hadi`, 2026-12-08. **Not a decision.** It changes decided contracts C0 (gyro in standby for modes 0
> and 4), C1 (window contents), C3 (feature count, option B only), C4 (model input size, option B only) and the C7 RAM
> budget, so it goes to the team. Numbers below are estimates unless they quote a contract.

## 1. Problem

Today the model sees accelerometer-only windows (150 x 3, 100 Hz, ±4 g, 512 counts/g) in the **wand frame**
(X out of the tip, Y left, Z up out of the board; C1.3). The features are per-segment means (which still contain gravity)
and energies (C3).

What we want from gestures:
- **The direction you face must not matter**: rotation about the world vertical, i.e. heading.
- **Vertical vs horizontal must matter**: a circle in the ground plane is a different gesture from a circle in a
  vertical plane, and raise is different from push_down.
- **Direction relative to the tip must matter**: a thrust (along the tip) is different from a line/swipe (across it).

What the current data does:
| Requirement | Accel-only, wand frame |
|---|---|
| Facing direction ignored | Yes, for free: an accelerometer cannot sense heading. |
| Thrust vs line | Yes: along the tip is X, across it is Y/Z. |
| Flat vs upright circle | Only while the wand keeps the grip it was trained with. Gravity is known only when the wand is still. During a gesture the wand tilts, and the accelerometer cannot tell a tilt from a push. |
| Grip roll (wand held rotated about the tip) | No: "up" moves from Z to Y. `train.py --augment roll=` only partly covers it. |

## 2. Proposal: a gravity-aligned, heading-free frame

Re-express every sample in three directions:
- **up (U)**: opposite to gravity;
- **forward (F)**: the tip direction, projected onto the ground plane;
- **left (L)**: U x F, at right angles to both.

The frame is fixed **at the trigger**, from the gravity estimate and the tip direction during the 15 pre-trigger
samples. Through the 150-sample window the gyro tracks how the wand turns, so every sample is rotated back into that
start frame. The heading the frame starts at is thrown away: the result depends on where the tip pointed at the start,
not on the compass.

Result:
- facing direction does not matter;
- flat vs upright circles differ (one has motion in U, the other does not);
- thrust vs line differ (along F vs across it);
- grip roll stops mattering.

**Why the gyro is needed.** The tilt of the wand during a fast gesture can only be tracked by integrating the angular
rate. `firmware/src/imu_fusion.{h,c}` (Mode 5, ticket IMU-1) already does this in integer C: a gravity estimate rotated
by the gyro and pulled slowly toward the accelerometer (`grav`), gravity-removed acceleration (`lin`) and a heading
(`heading`, drifts, no magnetometer; we would only use differences within one 1.5 s window).

**Edge case.** When the tip points straight up or down, "forward projected onto the ground" is undefined. Fall back to
the wand Y axis projected onto the ground (spec detail, to be fixed in the implementation brief).

## 3. Options

| | A. Rotated accel only | B. Rotated accel + gyro rates |
|---|---|---|
| Model input | 150 x 3 (U, F, L accel) | 150 x 6 (U, F, L accel + 3 gyro rates in wand frame) |
| Features (C3) | 60, unchanged definition | 120 (same mean/energy per axis, 6 axes) |
| MLP (C4) | unchanged shape (60 -> 16 -> 9) | 120 -> 16 -> 9 (W1 +960 B flash) |
| Helps most | flat vs upright circle, raise/push_down, grip roll | also `twist` (almost pure rotation about the tip) and wrist-flick lines |
| Contract changes | C0, C1 | C0, C1, C3, C4, C7 |

Gyro scaling for option B: raw gyro at ±1000 °/s is 32.8 LSB/(°/s); shifted right by 4 (as the accel, C1.1) it is
about 2.05 counts/(°/s) and fits the C3 input range [-2048, 2047], so `features.c` works unchanged per axis.

Alternative not recommended: use the gyro **separately** (for example a hand-written rule for `twist` next to the
model). It works, but gives two systems to tune that can disagree.

**Recommendation (needs a team decision): option A first**, then B only if `twist` or wrist-flick lines stay weak on
real data. A keeps the model, the features and nearly all of the RAM budget.

## 4. RAM (estimates against the C7 budget: 3660 B used of 8192 B, at least 2 KB must stay free)

| Item | Today | A | B |
|---|---:|---:|---:|
| Capture buffer | 900 | 900 | 1800 |
| Pre-trigger ring (16 entries; 6 B -> 12 B each) | 96 | 192 | 192 |
| Drain staging (8 records x 12 B, as Mode 5) | 96 | 96 | 96 |
| Fusion state `imu_t` + frame | 0 | ~40 | ~40 |
| Features | 120 | 120 | 240 |
| MLP x8 | 60 | 60 | 120 |
| k-NN templates (4 x 5 x x8 size) | 1200 | 1200 | 2400 |
| **Total (rest of the C7 budget unchanged)** | **3660** | **~3800 (46 %)** | **~6080 (74 %)** |

Option B lands right at the 25 % headroom line (C7 D5). Keeping it would need fewer k-NN templates (for example 4 x 3)
or k-NN on the accel features only.

## 5. Other costs and risks

- **Re-record all training data.** Existing recordings have no gyro. Recommended: the recording firmware streams the
  raw 6 axes (accel + gyro, wand frame) and the Python tools do the rotation, with a reference implementation that
  the firmware must match bit for bit (as `features_ref.py` does for C3). Then the same recordings can be re-cut if the
  frame rule changes. Needs a C2 stream change: 12 B per sample, 1200 B/s, within 115200 baud (~11.5 kB/s).
- **Gyro bias calibration.** `imu_fusion` measures the bias at start (hold still about 0.85 s). Open: re-calibrate
  whenever the wand is idle, or only at power-on.
- **Power.** The gyro adds about 3.6 mA (MPU6050 datasheet, gyro on); check against the battery plan.
- **Trigger (C1.9).** The trigger can stay on the accelerometer magnitude; no change proposed.
- **Bench first.** Mode 5 already streams 6 axes: record a few flat and upright circles there and check that `grav`
  holds steady through a gesture before committing.

## 6. Decisions needed

- **C8-D1.** Adopt the gravity-aligned, heading-free frame for the gesture pipeline (gyro on in modes 0 and 4)? Yes / no.
- **C8-D2.** Option A (rotated accel only) or B (plus gyro rates)?
- **C8-D3.** Record raw 6 axes and rotate in Python + firmware (recommended), or rotate on the wand before streaming?
- **C8-D4.** Gyro bias: re-calibrate when idle, or power-on only?
<!-- [END AI-GENERATED] -->
