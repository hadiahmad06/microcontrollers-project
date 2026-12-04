// [AI-GENERATED: Claude Code]
/**
 * @file tap.h
 * @brief Software double-tap detector on wand-frame samples (ticket TAP-1; contract C5 Events).
 *
 * The MPU6050 has no click engine, so this module replaces the LIS3DH double click with the same timing:
 * a tap is a short spike (at most TAP_LIMIT samples) of the high-passed signal at or above TAP_THS on any
 * axis; a double tap is a second tap that starts after TAP_LATENCY samples and within TAP_WINDOW more.
 * Spec: docs/agent/hadi/briefs/MPU_spec.md section 5. All values are counts at 512 counts per g (C1.1) and
 * samples at 100 Hz; each can be overridden at compile time for bench tuning (-DTAP_THS=...).
 * No float, no malloc, no blocking; about 10 bytes of state.
 */
#ifndef TAP_H
#define TAP_H

#include <stdbool.h>
#include <stdint.h>

#ifndef TAP_THS
#define TAP_THS     768   /**< high-passed counts: 1.5 g at 512 counts/g (the old LIS3DH CLICK_THS) */
#endif
#ifndef TAP_LIMIT
#define TAP_LIMIT   4     /**< a tap is at most this many consecutive samples at/above TAP_THS (40 ms) */
#endif
#ifndef TAP_LATENCY
#define TAP_LATENCY 16    /**< samples ignored after the first tap ends (160 ms) */
#endif
#ifndef TAP_WINDOW
#define TAP_WINDOW  48    /**< samples after the latency in which the second tap must start (480 ms) */
#endif

/* Range checks for overridden values (review TAP-1R F1): cnt and timer are uint8_t, the threshold is an int16_t. */
#if (TAP_THS < 1) || (TAP_THS > 4095)
#error "TAP_THS must be 1..4095 (|high-pass| <= 4095 counts)"
#endif
#if (TAP_LIMIT < 1) || (TAP_LIMIT > 254)
#error "TAP_LIMIT must be 1..254 (cnt is uint8_t and counts to TAP_LIMIT + 1)"
#endif
#if (TAP_LATENCY < 1) || (TAP_LATENCY > 255)
#error "TAP_LATENCY must be 1..255 (timer is uint8_t)"
#endif
#if (TAP_WINDOW < 1) || (TAP_WINDOW > 255)
#error "TAP_WINDOW must be 1..255 (timer is uint8_t)"
#endif

/** Detector state; treat as opaque, set up with tap_init. */
typedef struct {
    int16_t base[3];  /**< low-pass baseline per axis (high-pass = sample - base) */
    uint8_t state;    /**< state machine (TAP_ST_* in tap.c) */
    uint8_t cnt;      /**< samples at/above the threshold in the current tap */
    uint8_t timer;    /**< samples counted in LATENCY or WINDOW */
    uint8_t primed;   /**< 1 once base holds a sample */
} tap_t;

/**
 * Reset a detector: IDLE, not primed (the next sample becomes the baseline).
 * @param t detector state
 */
void tap_init(tap_t *t);

/**
 * Feed one wand-frame sample (call once per drained sample, in order).
 * @param t detector state (from tap_init)
 * @param s X, Y, Z, each in [-2048, 2047]
 * @return true on the sample that completes a double tap (the first sample below the threshold after the
 *         second tap), false otherwise
 */
bool tap_feed(tap_t *t, const int16_t s[3]);

#endif /* TAP_H */
// [END AI-GENERATED]
