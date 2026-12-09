// [AI-GENERATED: Claude Code]
/**
 * @file frame.h
 * @brief Gravity-aligned, heading-free gesture frame (decision 2026-12-08, CONTRACTS C8).
 *
 * Re-expresses each accelerometer sample in three directions instead of the wand axes:
 *  - F (forward): a horizontal direction that follows where the tip points while the wand is still and is held
 *    fixed in the room (turned only by the gyro) while it moves, so one gesture is seen in one frame;
 *  - L (left):    U x F;
 *  - U (up):      opposite to gravity, from the gyro-stabilised gravity of imu_fusion.
 * Output order {F, L, U} takes the old {X, Y, Z} slots: a wand held flat and level gives the same numbers as before.
 * The compass direction the user faces does not matter; vertical vs horizontal motion and along vs across the tip do.
 *
 * Fixed point: unit vectors in Q14 (16384 = 1). Angles per sample in Q15 rad, as imu_fusion step 2.
 * Bit-exact Python twin: tools/frame_ref.py. No float, no malloc, no blocking; C99 '/' only, no shift of negatives.
 */
#ifndef FRAME_H
#define FRAME_H

#include <stdint.h>
#include <stdbool.h>

#include "imu_fusion.h"

#define FRAME_ONE        16384  /**< 1.0 in Q14 */
#define FRAME_STILL_W    656    /**< still: every bias-removed gyro axis below 20 deg/s (32.8 counts per deg/s) */
#define FRAME_STILL_A    102    /**< still: every linear-acceleration axis below 0.2 g (512 counts per g) */
#define FRAME_PULL_DIV   8      /**< while still, F moves 1/8 of the way to the tip direction per sample */
#define FRAME_MIN_PROJ   4096   /**< tip projection shorter than 0.25: tip near vertical, no pull */

/** Frame state. Treat as opaque; set up with frame_init. */
typedef struct {
    int32_t f[3];   /**< forward unit vector in wand frame, Q14 */
    bool    ready;  /**< f has been set from a first sample */
} frame_t;

/**
 * Reset the frame: the next frame_feed sets F from the tip direction.
 * @param fr frame state (must not be NULL)
 * @return None.
 */
void frame_init(frame_t *fr);

/**
 * Rotate one sample into the {F, L, U} frame. Call once per sample, right after imu_feed returned true.
 * @param fr  frame state (must not be NULL)
 * @param m   fusion state after imu_feed (its gyro bias is used)
 * @param io  imu_feed output for this sample (grav, lin)
 * @param a   accel in wand frame, counts (512/g), each in [-2048, 2047]
 * @param w   raw gyro in wand frame, counts (32.8 per deg/s), as given to imu_feed
 * @param out receives {F, L, U} accel, counts, each clamped to [-2048, 2047] (contract C1.1 range)
 * @return None.
 */
void frame_feed(frame_t *fr, const imu_t *m, const imu_out_t *io, const int16_t a[3], const int16_t w[3],
                int16_t out[3]);

#endif /* FRAME_H */
// [END AI-GENERATED]
