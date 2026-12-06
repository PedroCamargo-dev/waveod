/*
 * The core clock. At start-up 600 MHz, as the original application sets it (FUN_0001BCA4, read from its MMIO
 * trace: research/extracted/mmio_trace.txt; the bootloader already leaves it so, tools/clockstatus.py on the
 * pedal); later the overclock the settings choose (clock_set, platform.h plat_set_core_mhz).
 *
 * Only the core's part of the clock tree moves, in a Teensy 4's order (set_arm_clock):
 *   1. VDD_SOC (DCDC_REG3.TRG) up first when the clock goes up;
 *   2. periph_clk on periph_clk2 = PLL3 / 4 (120 MHz; the crystal when PLL3 is off) while the ARM PLL changes;
 *   3. ARM PLL (PLL1) 24 MHz x DIV / 2: powered down, then enabled, used once it locks (600 MHz if it does not);
 *   4. ARM_PODF, AHB /1 (the core), IPG /4;
 *   5. pre_periph_clk = PLL1 / ARM_PODF, periph_clk back on it;
 *   6. VDD_SOC down last when the clock went down.
 * The first version kept the core on the 24 MHz crystal during the change and changed PLL1's divider while it
 * ran: on the pedal the LCD lost its picture and the change to 696 MHz reset the pedal.
 *
 *            PLL1      ARM_PODF  core     IPG (/4)   VDD_SOC
 *   600 MHz  1200 MHz  /2        600 MHz  150 MHz    1.275 V (TRG 0x13, the bootloader's)
 *   696 MHz   696 MHz  /1        696 MHz  174 MHz    1.325 V (TRG 0x15)
 *   720 MHz   720 MHz  /1        720 MHz  180 MHz    1.350 V (TRG 0x16)
 *   792 MHz   792 MHz  /1        792 MHz  198 MHz    1.400 V (TRG 0x18)   experimental
 *   816 MHz   816 MHz  /1        816 MHz  204 MHz    1.425 V (TRG 0x19)   experimental
 * IPG_PODF stops at /4, so with the overclock the IPG bus runs above its 150 MHz (as a Teensy 4 at these clocks
 * does); the ADC that reads the knobs takes its clock from it (controls.c divides it further then). The voltages
 * are a Teensy 4's for the same chip (1.25 V at 600 MHz, + 25 mV per 28 MHz above).
 * Nothing else moves: the SDRAM (PLL2 PFD2) and the flash (PLL3 PFD0) have their own clocks, the other users set
 * theirs (lcd.c the video PLL, usb_dcd.c the USB PLL, midi_hw.c the UART clock it gets), the GPTs and PERCLK
 * count the crystal.
 *
 * Runs from ITCM with interrupts off; the time base follows before they come back (time_set_core_hz).
 */
#include "board/qme200/board.h"
#include "board/qme200/regs.h"
#include "platform/safety.h"
#include "platform/time.h"

#define CCM_CACRR   (CCM + 0x10)
#define CCM_CBCDR   (CCM + 0x14)
#define CCM_CDHIPR  (CCM + 0x48)
#define PLL_ARM     (ANATOP + 0x00)
#define DCDC_REG0   0x40080000u
#define DCDC_REG3   0x4008000cu

#define CBCDR_PERIPH_CLK_SEL  (1u << 25)
#define CBCDR_PERIPH_CLK2_PODF (7u << 27)
#define CBCDR_AHB_PODF        (7u << 10)
#define CBCDR_IPG_PODF        (3u << 8)
#define CBCMR_PERIPH_CLK2_SEL (3u << 12)
#define CBCMR_PRE_PERIPH_SEL  (3u << 18)
#define PLL_LOCK      (1u << 31)
#define PLL_BYPASS    (1u << 16)
#define PLL_BYPASS_SRC (3u << 14)
#define PLL_ENABLE    (1u << 13)
#define PLL_POWERDOWN (1u << 12)
#define PLL_DIV       0x7fu
#define DCDC_TRG      0x1fu

static const struct core_clock {
    uint16_t mhz;
    uint8_t pll_div, arm_podf, trg;
} clocks[] = {
    { 600, 100, 2, 0x13 },                      /* 0.8 V + 19 x 25 mV = 1.275 V */
    { 696, 58, 1, 0x15 },                       /* 1.325 V */
    { 720, 60, 1, 0x16 },                       /* 1.350 V */
    { 792, 66, 1, 0x18 },                       /* 1.400 V, experimental */
    { 816, 68, 1, 0x19 },                       /* 1.425 V, experimental */
};
#define CLOCKS ((int)(sizeof clocks / sizeof clocks[0]))

/* the CCM handshake after a divider or mux change (CDHIPR busy bits) */
static void handshake(void)
{
    for (int i = 0; i < 100000 && (R32(CCM_CDHIPR) & 0x1002bu); i++) {}  /* SEMC, AHB, PERIPH2, PERIPH, ARM */
}

static void set_voltage(uint32_t trg)
{
    R32(DCDC_REG3) = (R32(DCDC_REG3) & ~DCDC_TRG) | trg;
    for (int i = 0; i < 100000 && !(R32(DCDC_REG0) & (1u << 31)); i++) {}      /* STS_DC_OK */
}

/* the clocks already as `c` sets them */
static int at(const struct core_clock *c)
{
    uint32_t pll = R32(PLL_ARM), cbcdr = R32(CCM_CBCDR), cbcmr = R32(CCM_CBCMR);
    return (pll & PLL_LOCK) && !(pll & (PLL_BYPASS | PLL_POWERDOWN)) && (pll & PLL_ENABLE) &&
           (pll & PLL_DIV) == c->pll_div && (R32(CCM_CACRR) & 7u) == c->arm_podf - 1u &&
           !(cbcdr & CBCDR_PERIPH_CLK_SEL) && !(cbcdr & CBCDR_AHB_PODF) && (cbcdr & CBCDR_IPG_PODF) == CBCDR_IPG_PODF &&
           (cbcmr & CBCMR_PRE_PERIPH_SEL) == CBCMR_PRE_PERIPH_SEL && (R32(DCDC_REG3) & DCDC_TRG) == c->trg;
}

/* ARM PLL to a new divider: powered down first, so LOCK is the new frequency's (with the divider changed while it
   runs, LOCK can still read the old lock for a while); 1 when it locked */
static int pll_arm(uint32_t div)
{
    R32(PLL_ARM) = PLL_POWERDOWN | PLL_BYPASS;
    R32(PLL_ARM) = PLL_ENABLE | PLL_BYPASS | div;
    int i = 0;
    while (i < 1000000 && !(R32(PLL_ARM) & PLL_LOCK))
        i++;
    if (i >= 1000000)
        return 0;
    R32(PLL_ARM) = PLL_ENABLE | div;
    return 1;
}

/* the clocks of `c` (or 600 MHz when the PLL does not lock at c's); returns the one set (one copy: ITCM is short) */
__attribute__((noinline)) static const struct core_clock *apply(const struct core_clock *c)
{
    uint32_t mhz = c->mhz;

    /* 1. a higher voltage before the clock goes up (STS_DC_OK may not drop at once: 1 ms more to settle) */
    safety_clock_stage(1, mhz);
    if (c->trg > (R32(DCDC_REG3) & DCDC_TRG)) {
        set_voltage(c->trg);
        time_delay_us(1000);
    }
    safety_clock_stage(2, mhz);

    /* 2. the core on PLL3 / 4 = 120 MHz while PLL1 changes (as a Teensy 4 does), the crystal when PLL3 is off:
       not the crystal's 24 MHz, so the bus keeps feeding the LCD controller and the DMA */
    uint32_t usb1 = R32(ANATOP + 0x10), need = (1u << 31) | (1u << 13) | (1u << 12);   /* LOCK, ENABLE, POWER */
    int pll3 = (usb1 & need) == need && !(usb1 & PLL_BYPASS) && !(R32(CCM + 0x0c) & 1u); /* CCSR: pll3_sw = PLL3 */
    R32(CCM_CBCDR) = (R32(CCM_CBCDR) & ~CBCDR_PERIPH_CLK2_PODF) | (pll3 ? 3u << 27 : 0u);
    R32(CCM_CBCMR) = (R32(CCM_CBCMR) & ~CBCMR_PERIPH_CLK2_SEL) | (pll3 ? 0u : 1u << 12);
    handshake();
    R32(CCM_CBCDR) |= CBCDR_PERIPH_CLK_SEL;
    handshake();
    safety_clock_stage(pll3 ? 3 : 0x13, mhz);

    /* 3. ARM PLL */
    if (!pll_arm(c->pll_div)) {
        c = &clocks[0];
        safety_clock_stage(0x14, mhz);
        pll_arm(c->pll_div);
    }
    safety_clock_stage(4, mhz);

    /* 4. dividers */
    R32(CCM_CACRR) = c->arm_podf - 1u;
    handshake();
    R32(CCM_CBCDR) &= ~CBCDR_AHB_PODF;                                          /* AHB /1 */
    handshake();
    R32(CCM_CBCDR) = (R32(CCM_CBCDR) & ~CBCDR_IPG_PODF) | (3u << 8);            /* IPG /4 */
    safety_clock_stage(5, mhz);

    /* 5. the core on the ARM PLL */
    R32(CCM_CBCMR) = (R32(CCM_CBCMR) & ~CBCMR_PRE_PERIPH_SEL) | CBCMR_PRE_PERIPH_SEL;
    R32(CCM_CBCDR) &= ~CBCDR_PERIPH_CLK_SEL;
    handshake();
    safety_clock_stage(6, mhz);

    /* 6. a lower voltage once the clock is down */
    if (c->trg < (R32(DCDC_REG3) & DCDC_TRG))
        set_voltage(c->trg);
    safety_clock_stage(7, mhz);
    return c;
}

/* The registers behind the clock tree (platform/clocks.h, clocktree.c decodes them), read by clock_snapshot
   before clock_init changes anything: what the bootloader left. */
const uint32_t clock_reg_addr[CLOCK_REGS] = {
    /* CCM: CCSR CACRR CBCDR CBCMR CSCMR1 CSCMR2 CSCDR1 CS1CDR CS2CDR CDCDR CSCDR2 CSCDR3 CLPCR */
    0x400fc00cu, 0x400fc010u, 0x400fc014u, 0x400fc018u, 0x400fc01cu, 0x400fc020u, 0x400fc024u, 0x400fc028u,
    0x400fc02cu, 0x400fc030u, 0x400fc038u, 0x400fc03cu, 0x400fc054u,
    /* CCM_ANALOG: PLL_ARM USB1 USB2 SYS SYS_SS SYS_NUM SYS_DENOM AUDIO VIDEO ENET PFD_480 PFD_528,
       PMU_REG_CORE MISC0 MISC2 */
    0x400d8000u, 0x400d8010u, 0x400d8020u, 0x400d8030u, 0x400d8040u, 0x400d8050u, 0x400d8060u, 0x400d8070u,
    0x400d80a0u, 0x400d80e0u, 0x400d80f0u, 0x400d8100u, 0x400d8140u, 0x400d8150u, 0x400d8170u,
    /* DCDC: REG0-3 */
    0x40080000u, 0x40080004u, 0x40080008u, 0x4008000cu,
    /* SEMC: MCR IOCR BMCR0 BR0 SDRAMCR0-3 */
    0x402f0000u, 0x402f0004u, 0x402f0008u, 0x402f0010u, 0x402f0040u, 0x402f0044u, 0x402f0048u, 0x402f004cu,
    /* FlexSPI: MCR0-2 AHBCR FLSHA1CR0 FLSHA1CR1 FLSHA1CR2 FLSHCR4 DLLACR */
    0x402a8000u, 0x402a8004u, 0x402a8008u, 0x402a800cu, 0x402a8060u, 0x402a8070u, 0x402a8080u, 0x402a8094u,
    0x402a80c0u,
    /* TEMPMON: TEMPSENSE0 (the count), TEMPSENSE2 (the panic threshold, app/recovery.c) */
    0x400d8180u, 0x400d8290u,
};
uint32_t clock_reg_boot[CLOCK_REGS];

void clock_snapshot(void)
{
    for (int i = 0; i < CLOCK_REGS; i++)
        clock_reg_boot[i] = R32(clock_reg_addr[i]);
}

int clock_init(void)
{
    if (at(&clocks[0]))
        return 0;
    apply(&clocks[0]);
    safety_clock_stage(0, 600);
    return 1;
}

uint32_t clock_set(uint32_t mhz, void (*running)(uint32_t hz))
{
    const struct core_clock *c = 0;
    for (int i = 0; i < CLOCKS; i++)
        if (clocks[i].mhz == mhz)
            c = &clocks[i];
    if (!c)
        return 0;
    uint32_t hz = mhz * 1000000u;
    if (at(c))
        return hz;
    uint32_t primask;
    __asm volatile("mrs %0, primask\n cpsid i" : "=r"(primask) :: "memory");
    c = apply(c);
    hz = c->mhz * 1000000u;
    time_set_core_hz(hz);                       /* SysTick and the delays, before any interrupt runs */
    if (running)
        running(hz);                            /* the audio engine's block timing (the overload guard) too */
    safety_clock_stage(8, c->mhz);              /* running on it: plat_set_core_mhz clears the record after 10 ms */
    __asm volatile("msr primask, %0" :: "r"(primask) : "memory");
    return hz;
}
