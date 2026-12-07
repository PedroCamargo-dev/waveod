/*
 * The clock tree, read only: the registers that set it (the clock controller, the PLLs and their fractional
 * dividers, the core regulator, the SDRAM and flash controllers) as the bootloader left them, read first thing at
 * start-up before the firmware sets its core clock, and as they read now; and the frequencies they give.
 *
 * What it is for: before the core goes past 600 MHz, whether the SDRAM (SEMC) or the flash (FlexSPI) clock is
 * taken from the core's (periph_clk), which would raise them with it.
 */
#pragma once

#include <stdint.h>

/* The registers: address, value at start-up and now. Returns how many were written (0: none, the PC). */
int plat_clock_regs(uint32_t *addr, uint32_t *boot, uint32_t *now, int max);

struct clock_tree {
    uint32_t core, ipg;             /* Hz (AHB = the core); 0 = off or not understood */
    uint32_t semc, flexspi;         /* the SDRAM and flash controllers' root clocks */
    uint32_t pll_arm, pll_sys, pll_usb1;
    uint16_t vdd_soc_mv;            /* the core regulator's target (DCDC) */
    uint8_t semc_on_core;           /* the SDRAM clock taken from periph_clk: it follows the core */
    uint8_t flexspi_on_core;        /* the flash clock too (FlexSPI from semc_clk_root_pre on periph_clk) */
};

/* Derived from the registers as they were at start-up (`boot` = 1) or as they are now. */
void plat_clock_tree(int boot, struct clock_tree *out);

/* Both trees as text (a few lines), for the diagnostics and the editor protocol. */
void plat_clock_diag(char *out, unsigned size);
