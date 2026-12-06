/*
 * The RTWDOG's timeout from a measurement of its clock (safety.c); apart so the host tests reach it.
 *
 * The clock ("LPO": 32 kHz in the reference manual, 40.8 kHz on the pedal) is counted over WD_PLAN_WINDOW_MS with
 * the /256 prescaler (coarse: no clock up to 335 MHz wraps the 16-bit counter) and, when that count is small,
 * again without it (fine). A count is off by up to one tick, so the clock is anywhere between n - 1 and n + 1 ticks
 * per window. The plan arms the watchdog only when its timeout stays longer than the software watchdog's period
 * plus a margin at the fastest clock the count allows: the RTWDOG must never restart the pedal before the software
 * watchdog would, or a long operation of the main loop could restart it in a loop. A clock too fast for the
 * 16-bit timeout (above ~8 MHz), one that does not count, or counts that disagree with the prescaler leave it off.
 */
#pragma once

#include <stdint.h>
#include "platform/safety.h"

#define WD_PLAN_WINDOW_MS  50u
#define WD_PLAN_MARGIN_MS  500u             /* over SAFETY_FEED_MS */
#define WD_PLAN_FINE_BELOW 250u             /* coarse counts below this are counted again without the prescaler */

struct wd_plan {
    uint32_t hz;                            /* the clock measured, Hz (0 = not counting) */
    uint16_t toval;                         /* TOVAL, 0 = leave the watchdog off */
    uint8_t pres;                           /* 1 = clock / 256 */
};

/* coarse: ticks over the window with /256; fine: without (used when coarse < WD_PLAN_FINE_BELOW) */
static inline struct wd_plan wd_plan(uint32_t coarse, uint32_t fine)
{
    struct wd_plan p = { 0, 0, 0 };
    const uint64_t per_s = 1000u / WD_PLAN_WINDOW_MS;
    int use_fine = coarse < WD_PLAN_FINE_BELOW;
    uint64_t n = use_fine ? fine : coarse, div = use_fine ? 1u : 256u;
    if (!n)
        return p;
    p.hz = (uint32_t)(n * div * per_s);
    /* the two counts started a few microseconds apart: they agree within a tick of the prescaled one */
    if (use_fine && (fine + 2u * 256u < coarse * 256u || fine > (coarse + 2u) * 256u))
        return p;
    uint64_t ticks = (uint64_t)p.hz * SAFETY_HW_MS / 1000u;
    int pres = ticks > 0xffffu;
    if (pres)
        ticks = (ticks + 255u) / 256u;
    if (ticks > 0xffffu)
        ticks = 0xffffu;
    if (!ticks)
        ticks = 1;
    uint64_t fastest = (n + 1u) * div * per_s;
    uint64_t shortest_ms = ticks * (pres ? 256u : 1u) * 1000u / fastest;
    if (shortest_ms < SAFETY_FEED_MS + WD_PLAN_MARGIN_MS)
        return p;
    p.toval = (uint16_t)ticks;
    p.pres = (uint8_t)pres;
    return p;
}
