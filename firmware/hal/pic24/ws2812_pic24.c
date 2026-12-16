// [AI-GENERATED: Claude Code]
/**
 * @file ws2812_pic24.c
 * @brief WS2812 frame output, see ws2812_pic24.h. The bit timing lives in ws2812_send.s.
 */
#include "ws2812_pic24.h"
#include "board.h"
#include "p24_regs.h"

/** Cycle-counted sender in ws2812_send.s (interrupts must already be masked). */
extern void ws2812_send_asm(const uint8_t *p, uint16_t n);

/** board_millis() at the end of the last frame. */
static uint16_t s_last_ms;
/** true once a frame has been sent (the gap check only applies after that). */
static bool s_sent;

void ws2812_init(void)
{
    LATBbits.LATB5 = 0;                /* LATB5 = 0: data line idles low (also the WS2812 reset level) */
    ODCBbits.ODB5 = 1;                 /* ODB5 = 1: RB5 open-drain; LAT = 1 releases the line to the 1 kOhm 5 V pull-up */
    TRISBbits.TRISB5 = 0;              /* TRISB5 = 0: RB5 (pin 14, 5 V tolerant) is an output */
}

bool ws2812_show(const uint8_t *bytes, uint16_t n)
{
    uint16_t saved_ipl;

    /* >= 3 ticks of the 1 ms timer: >= 1 ms of low line even if a tick was pending (not yet counted) when
     * s_last_ms was read (review B7-1R F3). WS2812 reset needs >= 300 us. */
    if (s_sent && (uint16_t)(board_millis() - s_last_ms) < 3U) {
        return false;
    }

    saved_ipl = SRbits.IPL;
    SRbits.IPL = 7;                    /* IPL<2:0> = 7: CPU priority 7, masks every maskable interrupt during the frame */
    ws2812_send_asm(bytes, n);
    SRbits.IPL = saved_ipl;            /* IPL<2:0>: restore the previous CPU priority */

    s_last_ms = board_millis();
    s_sent = true;
    return true;
}
// [END AI-GENERATED]
