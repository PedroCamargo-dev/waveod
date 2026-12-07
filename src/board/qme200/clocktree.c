/*
 * The clock tree decoded from its registers (platform/clocks.h), as the i.MX RT1060 reference manual draws it
 * (chapter 14, CCM; chapter 13, CCM_ANALOG):
 *
 *   PLL1 (ARM)   24 MHz x DIV_SELECT / 2
 *   PLL2 (SYS)   24 MHz x (20 or 22) + 24 MHz x NUM / DENOM, PFD0-3 = PLL2 x 18 / FRAC
 *   PLL3 (USB1)  24 MHz x (20 or 22), PFD0-3 = PLL3 x 18 / FRAC; pll3_sw_clk = PLL3 or its bypass (CCSR)
 *   pre_periph_clk  CBCMR.PRE_PERIPH_CLK_SEL: PLL2, PLL2 PFD2, PLL2 PFD0, PLL1 / ARM_PODF
 *   periph_clk2     CBCMR.PERIPH_CLK2_SEL: pll3_sw_clk, the crystal, PLL2's bypass; / PERIPH_CLK2_PODF
 *   periph_clk      CBCDR.PERIPH_CLK_SEL: pre_periph_clk or periph_clk2
 *   core (AHB)      periph_clk / AHB_PODF; IPG = AHB / IPG_PODF
 *   semc_clk_root_pre  CBCDR.SEMC_CLK_SEL: periph_clk, or the alternative (SEMC_ALT_CLK_SEL: PLL2 PFD2, PLL3 PFD1)
 *   SEMC            semc_clk_root_pre / SEMC_PODF
 *   FlexSPI         CSCMR1.FLEXSPI_CLK_SEL: semc_clk_root_pre, pll3_sw_clk, PLL2 PFD2, PLL3 PFD0; / FLEXSPI_PODF
 *
 * tools/clockstatus.py decodes the same registers on the PC, on its own, as the check of this.
 */
#include "board/qme200/board.h"
#include "board/qme200/regs.h"
#include "platform/clocks.h"
#include "platform/safety.h"
#include "platform/sdram_code.h"           /* main-loop code: SDRAM, not ITCM */

#define OSC 24000000u

static int reg_index(uint32_t addr)
{
    for (int i = 0; i < CLOCK_REGS; i++)
        if (clock_reg_addr[i] == addr)
            return i;
    return -1;
}

static uint32_t value(int boot, uint32_t addr)
{
    int i = reg_index(addr);
    return i < 0 ? 0 : boot ? clock_reg_boot[i] : R32(addr);
}

int plat_clock_regs(uint32_t *addr, uint32_t *boot, uint32_t *now, int max)
{
    int n = max < CLOCK_REGS ? max : CLOCK_REGS;
    for (int i = 0; i < n; i++) {
        addr[i] = clock_reg_addr[i];
        boot[i] = clock_reg_boot[i];
        now[i] = R32(clock_reg_addr[i]);
    }
    return n;
}

/* a PFD output: parent x 18 / FRAC (12..35), 0 when gated */
static uint32_t pfd(uint32_t parent, uint32_t reg, int n)
{
    uint32_t b = (reg >> (8 * n)) & 0xffu, frac = b & 0x3fu;
    if ((b & 0x80u) || frac < 12)
        return 0;
    return (uint32_t)((uint64_t)parent * 18u / frac);
}

/* a PLL's output: off when powered down or its output gate closed, the crystal when bypassed */
static uint32_t pll(uint32_t reg, int power_is_on_bit, uint64_t locked_hz)
{
    int on = power_is_on_bit ? (reg >> 12) & 1 : !((reg >> 12) & 1);
    if (!(reg & (1u << 13)))                        /* ENABLE: the output gate */
        return 0;
    if (reg & (1u << 16))                           /* BYPASS: the source the BYPASS_CLK_SRC picks */
        return ((reg >> 14) & 3u) == 0 ? OSC : 0;
    return on ? (uint32_t)locked_hz : 0;
}

static uint32_t divided(uint32_t hz, uint32_t field)
{
    return hz / (field + 1u);
}

void plat_clock_tree(int b, struct clock_tree *t)
{
    uint32_t ccsr = value(b, 0x400fc00cu), cacrr = value(b, 0x400fc010u), cbcdr = value(b, 0x400fc014u),
             cbcmr = value(b, 0x400fc018u), cscmr1 = value(b, 0x400fc01cu);
    uint32_t arm = value(b, 0x400d8000u), usb1 = value(b, 0x400d8010u), sys = value(b, 0x400d8030u),
             num = value(b, 0x400d8050u) & 0x3fffffffu, denom = value(b, 0x400d8060u) & 0x3fffffffu,
             pfd480 = value(b, 0x400d80f0u), pfd528 = value(b, 0x400d8100u);

    t->pll_arm = pll(arm, 0, (uint64_t)OSC * (arm & 0x7fu) / 2u);
    uint64_t sys_hz = (uint64_t)OSC * (20u + 2u * (sys & 1u)) + (denom ? (uint64_t)OSC * num / denom : 0);
    t->pll_sys = pll(sys, 0, sys_hz);
    t->pll_usb1 = pll(usb1, 1, (uint64_t)OSC * (20u + 2u * ((usb1 >> 1) & 1u)));
    uint32_t pll3_sw = (ccsr & 1u) ? OSC : t->pll_usb1;

    uint32_t pre;
    switch ((cbcmr >> 18) & 3u) {
    case 0:  pre = t->pll_sys; break;
    case 1:  pre = pfd(t->pll_sys, pfd528, 2); break;
    case 2:  pre = pfd(t->pll_sys, pfd528, 0); break;
    default: pre = divided(t->pll_arm, cacrr & 7u); break;
    }
    uint32_t clk2;
    switch ((cbcmr >> 12) & 3u) {
    case 0:  clk2 = pll3_sw; break;
    case 1:
    case 2:  clk2 = OSC; break;                     /* the crystal, or PLL2's bypass clock (the crystal too) */
    default: clk2 = 0; break;
    }
    clk2 = divided(clk2, (cbcdr >> 27) & 7u);
    uint32_t periph = (cbcdr & (1u << 25)) ? clk2 : pre;
    t->core = divided(periph, (cbcdr >> 10) & 7u);
    t->ipg = divided(t->core, (cbcdr >> 8) & 3u);

    int semc_alt = (cbcdr >> 6) & 1;
    uint32_t semc_pre = !semc_alt ? periph : (cbcdr & (1u << 7)) ? pfd(pll3_sw, pfd480, 1) : pfd(t->pll_sys, pfd528, 2);
    t->semc = divided(semc_pre, (cbcdr >> 16) & 7u);
    t->semc_on_core = (uint8_t)!semc_alt;

    uint32_t fsel = (cscmr1 >> 29) & 3u, froot;
    switch (fsel) {
    case 0:  froot = semc_pre; break;
    case 1:  froot = pll3_sw; break;
    case 2:  froot = pfd(t->pll_sys, pfd528, 2); break;
    default: froot = pfd(pll3_sw, pfd480, 0); break;
    }
    t->flexspi = divided(froot, (cscmr1 >> 23) & 7u);
    t->flexspi_on_core = (uint8_t)(fsel == 0 && !semc_alt);

    t->vdd_soc_mv = (uint16_t)(800u + 25u * (value(b, 0x4008000cu) & 0x1fu));
}

/* MHz with one decimal */
static void mhz(struct fmt *f, const char *name, uint32_t hz)
{
    uint32_t d = (hz + 50000u) / 100000u;
    fmt_str(f, name);
    fmt_dec(f, d / 10u);
    fmt_str(f, ".");
    fmt_dec(f, d % 10u);
}

static void tree_line(struct fmt *f, const char *title, int boot)
{
    struct clock_tree t;
    plat_clock_tree(boot, &t);
    fmt_str(f, title);
    mhz(f, " CPU ", t.core);
    mhz(f, " IPG ", t.ipg);
    mhz(f, " SEMC ", t.semc);
    mhz(f, " FLEXSPI ", t.flexspi);
    fmt_str(f, " VDD_SOC ");
    fmt_dec(f, t.vdd_soc_mv);
    fmt_str(f, " mV\n      ");
    mhz(f, "PLL1 ", t.pll_arm);
    mhz(f, " PLL2 ", t.pll_sys);
    mhz(f, " PLL3 ", t.pll_usb1);
    fmt_str(f, t.semc_on_core ? "  SEMC FOLLOWS THE CPU" : "  SEMC INDEPENDENT");
    fmt_str(f, t.flexspi_on_core ? ", FLEXSPI FOLLOWS THE CPU\n" : "\n");
}

void plat_clock_diag(char *out, unsigned size)
{
    struct fmt f;
    fmt_init(&f, out, size);
    tree_line(&f, "boot:", 1);
    tree_line(&f, "now: ", 0);
    struct crash_info c;
    if (safety_last_crash(&c)) {                /* the previous run's end, when it crashed */
        fmt_str(&f, "previous fault: cause ");
        fmt_dec(&f, c.cause);
        fmt_str(&f, " pc ");
        fmt_hex(&f, c.pc, 8);
        fmt_str(&f, " detail ");
        fmt_hex(&f, c.detail, 8);
        fmt_str(&f, " clock ");
        fmt_dec(&f, c.clock);
        fmt_str(&f, c.in_audio ? " audio" : "");
        fmt_str(&f, " at ");
        fmt_dec(&f, c.uptime_s);
        fmt_str(&f, " s\n");
    }
    unsigned places = safety_record_places();
    fmt_str(&f, "reset: SRSR ");
    fmt_hex(&f, safety_reset_status(), 8);
    fmt_str(&f, " record in");
    fmt_str(&f, places & 1u ? " SNVS" : "");
    fmt_str(&f, places & 2u ? " OCRAM" : "");
    fmt_str(&f, places & 4u ? " SDRAM" : "");
    fmt_str(&f, places & 7u ? "" : " none");
    fmt_str(&f, places & 0x80u ? ", SNVS writes" : ", SNVS DOES NOT write");
    fmt_str(&f, " CCGR5 ");
    fmt_hex(&f, R32(CCM_CCGR(5)), 8);
    fmt_str(&f, "\nmeasured: SWR ");
    fmt_dec(&f, measure_info[0]);
    fmt_str(&f, " GPT_CR ");
    fmt_hex(&f, measure_info[1], 8);
    fmt_str(&f, " ticks ");
    fmt_dec(&f, measure_info[2]);
    fmt_str(&f, " cycles ");
    fmt_dec(&f, measure_info[3]);
    fmt_str(&f, "\n");
}
