/* The RTWDOG's timeout from its measured clock (board/qme200/wd_plan.h). */
#include "board/qme200/wd_plan.h"
#include "test.h"

/* the timeout the plan gives with the clock at `hz`, in ms */
static uint64_t timeout_ms(struct wd_plan p, uint64_t hz)
{
    return (uint64_t)p.toval * (p.pres ? 256u : 1u) * 1000u / hz;
}

static void check_sweep(int use_fine, uint32_t n)
{
    uint32_t coarse = use_fine ? n / 256u : n, fine = use_fine ? n : 0;
    uint64_t div = use_fine ? 1u : 256u, per_s = 1000u / WD_PLAN_WINDOW_MS;
    struct wd_plan p = wd_plan(coarse, fine);
    if (!p.toval)
        return;
    /* never shorter than the software watchdog's period plus the margin, whatever the clock within the count */
    uint64_t fastest = (uint64_t)(n + 1u) * div * per_s;
    CHECK(timeout_ms(p, fastest) >= SAFETY_FEED_MS + WD_PLAN_MARGIN_MS, "n %u fine %d: %u ms at the fastest clock",
          (unsigned)n, use_fine, (unsigned)timeout_ms(p, fastest));
    /* at the measured clock: the 3 s asked for, or less (not under the period) when 16 bits are not enough */
    uint64_t at = timeout_ms(p, p.hz);
    CHECK(at <= SAFETY_HW_MS + 15u,"n %u fine %d: %u ms", (unsigned)n, use_fine, (unsigned)at);
}

void test_safety(void)
{
    /* the pedal's LPO (40840 Hz measured on the hardware), either coarse count: armed, /256, 3 s */
    for (uint32_t coarse = 7; coarse <= 8; coarse++) {
        struct wd_plan p = wd_plan(coarse, 2042);
        CHECK(p.hz == 40840 && p.pres && p.toval == 479, "LPO: %u Hz pres %u toval %u", (unsigned)p.hz, p.pres,
              p.toval);
        CHECK(timeout_ms(p, 40840) >= 2990 && timeout_ms(p, 40840) <= 3010, "LPO: %u ms",
              (unsigned)timeout_ms(p, 40840));
    }
    /* the reference manual's 32 kHz */
    struct wd_plan p = wd_plan(6, 1638);
    CHECK(p.toval && p.pres && p.hz == 32760, "32 kHz: %u Hz toval %u", (unsigned)p.hz, p.toval);

    /* not counting, or a count too coarse to trust: off */
    p = wd_plan(0, 0);
    CHECK(!p.toval && !p.hz, "no count");
    p = wd_plan(0, 1);
    CHECK(!p.toval && p.hz == 20, "1 tick: %u Hz toval %u", (unsigned)p.hz, p.toval);
    p = wd_plan(0, 2);
    CHECK(p.toval == 120 && !p.pres, "2 ticks: toval %u", p.toval);

    /* the counts disagree with the prescaler: off */
    p = wd_plan(100, 2000);
    CHECK(!p.toval, "inconsistent: toval %u", p.toval);
    p = wd_plan(0, 2042);
    CHECK(!p.toval, "prescaled count stopped: toval %u", p.toval);

    /* a fast clock: armed while 16 bits give at least 2 s at the fastest clock, then off */
    p = wd_plan(1100, 0);                       /* 5.6 MHz */
    CHECK(p.toval == 0xffff && p.pres && timeout_ms(p, p.hz) >= 2900, "5.6 MHz: toval %u, %u ms", p.toval,
          (unsigned)timeout_ms(p, p.hz));
    p = wd_plan(1600, 0);                       /* 8.2 MHz */
    CHECK(p.toval == 0xffff, "8.2 MHz: toval %u", p.toval);
    p = wd_plan(1700, 0);                       /* 8.7 MHz */
    CHECK(!p.toval && p.hz == 1700u * 256u * 20u, "8.7 MHz: toval %u", p.toval);
    p = wd_plan(4000, 0);                       /* 20 MHz */
    CHECK(!p.toval, "20 MHz: toval %u", p.toval);

    /* every count either path can give */
    for (uint32_t n = 0; n < 64000u; n++)
        check_sweep(1, n);
    for (uint32_t n = WD_PLAN_FINE_BELOW; n < 0x10000u; n++)
        check_sweep(0, n);
}
