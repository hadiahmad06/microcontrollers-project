// [AI-GENERATED: Claude Code]
/*
 * tap.c - SPEC STAND-IN for the software double-tap detector (MPU spec section 5).
 * Written by the tester (ticket TAP-1T) from the spec only, to prove the harness. Not firmware.
 */
#include "tap.h"

enum { ST_IDLE = 0, ST_TAP1, ST_LATENCY, ST_WINDOW, ST_TAP2, ST_QUIET };

void tap_init(tap_t *t)
{
    t->base[0] = 0;
    t->base[1] = 0;
    t->base[2] = 0;
    t->state = ST_IDLE;
    t->cnt = 0u;
    t->timer = 0u;
    t->primed = 0u;
}

bool tap_feed(tap_t *t, const int16_t s[3])
{
    int16_t hp[3];
    int16_t mag = 0;
    uint8_t a;
    bool above;

    if (t->primed == 0u) {
        for (a = 0u; a < 3u; a++) {
            t->base[a] = s[a];
        }
        t->primed = 1u;
    }
    for (a = 0u; a < 3u; a++) {
        int16_t m;
        hp[a] = (int16_t)(s[a] - t->base[a]);
        t->base[a] = (int16_t)(t->base[a] + (int16_t)(hp[a] / 8));
        m = (hp[a] < 0) ? (int16_t)(-hp[a]) : hp[a];
        if (m > mag) {
            mag = m;
        }
    }
    above = (mag >= TAP_THS);

    switch (t->state) {
    case ST_IDLE:
        if (above) {
            t->state = ST_TAP1;
            t->cnt = 1u;
        }
        break;
    case ST_TAP1:
        if (above) {
            t->cnt++;
            if (t->cnt > TAP_LIMIT) {
                t->state = ST_QUIET;
            }
        } else {
            t->state = ST_LATENCY;
            t->timer = 0u;
        }
        break;
    case ST_LATENCY:
        t->timer++;
        if (t->timer >= TAP_LATENCY) {
            t->state = ST_WINDOW;
            t->timer = 0u;
        }
        break;
    case ST_WINDOW:
        if (above) {
            t->state = ST_TAP2;
            t->cnt = 1u;
        } else {
            t->timer++;
            if (t->timer >= TAP_WINDOW) {
                t->state = ST_IDLE;
            }
        }
        break;
    case ST_TAP2:
        if (above) {
            t->cnt++;
            if (t->cnt > TAP_LIMIT) {
                t->state = ST_QUIET;
            }
        } else {
            t->state = ST_IDLE;
            return true;
        }
        break;
    default:
        if (!above) {
            t->state = ST_IDLE;
        }
        break;
    }
    return false;
}
// [END AI-GENERATED]
