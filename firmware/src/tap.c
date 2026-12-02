// [AI-GENERATED: Claude Code]
/**
 * @file tap.c
 * @brief Software double-tap detector (ticket TAP-1). Spec: docs/agent/hadi/briefs/MPU_spec.md section 5.
 *
 * The timing mirrors the LIS3DH click engine it replaces (ST AN3308 click description: threshold, TIME_LIMIT,
 * TIME_LATENCY, TIME_WINDOW; values from the former CONTRACTS.md C6.1 start values). No code was borrowed.
 */
#include "tap.h"

/* States of the detector (spec section 5, step 4). */
#define TAP_ST_IDLE    0u  /* waiting for the first tap */
#define TAP_ST_TAP1    1u  /* inside the first spike */
#define TAP_ST_LATENCY 2u  /* dead time after the first tap */
#define TAP_ST_WINDOW  3u  /* the second tap may start now */
#define TAP_ST_TAP2    4u  /* inside the second spike */
#define TAP_ST_QUIET   5u  /* spike too long to be a tap: wait until the signal falls */

void tap_init(tap_t *t)
{
    uint8_t a;
    for (a = 0u; a < 3u; a++) {
        t->base[a] = 0;
    }
    t->state = TAP_ST_IDLE;
    t->cnt = 0u;
    t->timer = 0u;
    t->primed = 0u;
}

bool tap_feed(tap_t *t, const int16_t s[3])
{
    uint8_t a;
    int16_t mag = 0;
    bool above;
    bool done = false;

    if (t->primed == 0u) {
        for (a = 0u; a < 3u; a++) {
            t->base[a] = s[a];  /* the first sample is the baseline: hp = 0 on it */
        }
        t->primed = 1u;
    }
    for (a = 0u; a < 3u; a++) {
        int16_t hp = (int16_t)(s[a] - t->base[a]);         /* |hp| <= 4095: both in [-2048, 2047] */
        int16_t m = (hp < 0) ? (int16_t)(-hp) : hp;
        t->base[a] = (int16_t)(t->base[a] + (hp / 8));     /* low-pass weight 1/8; C99 '/' truncates toward 0 */
        if (m > mag) {
            mag = m;
        }
    }
    above = (mag >= (int16_t)TAP_THS);

    switch (t->state) {
    case TAP_ST_IDLE:
        if (above) {
            t->state = TAP_ST_TAP1;
            t->cnt = 1u;
        }
        break;
    case TAP_ST_TAP1:
        if (above) {
            t->cnt++;
            if (t->cnt > (uint8_t)TAP_LIMIT) {
                t->state = TAP_ST_QUIET;      /* too long: a motion, not a tap */
            }
        } else {
            t->state = TAP_ST_LATENCY;        /* first tap ended on this sample */
            t->timer = 0u;
        }
        break;
    case TAP_ST_LATENCY:
        t->timer++;
        if (t->timer >= (uint8_t)TAP_LATENCY) {
            t->state = TAP_ST_WINDOW;
            t->timer = 0u;
        }
        break;
    case TAP_ST_WINDOW:
        if (above) {
            t->state = TAP_ST_TAP2;
            t->cnt = 1u;
        } else {
            t->timer++;
            if (t->timer >= (uint8_t)TAP_WINDOW) {
                t->state = TAP_ST_IDLE;       /* no second tap in time */
            }
        }
        break;
    case TAP_ST_TAP2:
        if (above) {
            t->cnt++;
            if (t->cnt > (uint8_t)TAP_LIMIT) {
                t->state = TAP_ST_QUIET;
            }
        } else {
            t->state = TAP_ST_IDLE;
            done = true;                      /* second tap ended: double tap */
        }
        break;
    default:                                  /* TAP_ST_QUIET */
        if (!above) {
            t->state = TAP_ST_IDLE;
        }
        break;
    }
    return done;
}
// [END AI-GENERATED]
