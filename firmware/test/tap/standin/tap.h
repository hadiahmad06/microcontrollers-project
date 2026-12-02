// [AI-GENERATED: Claude Code]
/*
 * tap.h - SPEC STAND-IN for the software double-tap detector (MPU spec section 5).
 * Written by the tester (ticket TAP-1T) from the spec only, to prove the harness. Not firmware.
 */
#ifndef TAP_H
#define TAP_H

#include <stdint.h>
#include <stdbool.h>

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

/**
 * Reset the detector: state IDLE, not primed.
 *
 * @param t detector to reset.
 * @return None.
 */
void tap_init(tap_t *t);

/**
 * Feed one wand-frame sample at 100 Hz.
 *
 * @param t detector state.
 * @param s sample {x, y, z}, each in [-2048, 2047].
 * @return true on the sample that completes a double tap, else false.
 */
bool tap_feed(tap_t *t, const int16_t s[3]);

#endif
// [END AI-GENERATED]
