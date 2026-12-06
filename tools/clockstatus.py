"""The pedal's clock tree (protocol 20, 0x1F000027): the registers as the bootloader left them, read first thing at
start-up before the firmware set its core clock, and as they read now, decoded here on their own (the pedal's own
decoding, board/qme200/clocktree.c, is printed beside it as the check).

    python tools/clockstatus.py                     the pedal over USB (close the editor / Studio first)
    python tools/clockstatus.py --emu FW.bin FW.elf the firmware in the emulator (its bootloader values are made up)
    python tools/clockstatus.py --save FILE.json    also the raw registers to a file

Only reads. What it answers before an overclock: whether the SDRAM controller (SEMC) and the flash controller
(FlexSPI) take their clock from the core's (periph_clk), in which case they would go up with the core.
Bit fields as the i.MX RT1060 reference manual gives them (CCM, CCM_ANALOG, DCDC, SEMC).
"""
import argparse
import json
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'studio'))

OSC = 24e6

NAMES = {
    0x400FC00C: 'CCM_CCSR', 0x400FC010: 'CCM_CACRR', 0x400FC014: 'CCM_CBCDR', 0x400FC018: 'CCM_CBCMR',
    0x400FC01C: 'CCM_CSCMR1', 0x400FC020: 'CCM_CSCMR2', 0x400FC024: 'CCM_CSCDR1', 0x400FC028: 'CCM_CS1CDR',
    0x400FC02C: 'CCM_CS2CDR', 0x400FC030: 'CCM_CDCDR', 0x400FC038: 'CCM_CSCDR2', 0x400FC03C: 'CCM_CSCDR3',
    0x400FC054: 'CCM_CLPCR',
    0x400D8000: 'PLL_ARM', 0x400D8010: 'PLL_USB1', 0x400D8020: 'PLL_USB2', 0x400D8030: 'PLL_SYS',
    0x400D8040: 'PLL_SYS_SS', 0x400D8050: 'PLL_SYS_NUM', 0x400D8060: 'PLL_SYS_DENOM', 0x400D8070: 'PLL_AUDIO',
    0x400D80A0: 'PLL_VIDEO', 0x400D80E0: 'PLL_ENET', 0x400D80F0: 'PFD_480', 0x400D8100: 'PFD_528',
    0x400D8140: 'PMU_REG_CORE', 0x400D8150: 'PMU_MISC0', 0x400D8170: 'PMU_MISC2',
    0x40080000: 'DCDC_REG0', 0x40080004: 'DCDC_REG1', 0x40080008: 'DCDC_REG2', 0x4008000C: 'DCDC_REG3',
    0x402F0000: 'SEMC_MCR', 0x402F0004: 'SEMC_IOCR', 0x402F0008: 'SEMC_BMCR0', 0x402F0010: 'SEMC_BR0',
    0x402F0040: 'SEMC_SDRAMCR0', 0x402F0044: 'SEMC_SDRAMCR1', 0x402F0048: 'SEMC_SDRAMCR2',
    0x402F004C: 'SEMC_SDRAMCR3',
    0x402A8000: 'FLEXSPI_MCR0', 0x402A8004: 'FLEXSPI_MCR1', 0x402A8008: 'FLEXSPI_MCR2', 0x402A800C: 'FLEXSPI_AHBCR',
    0x402A8060: 'FLEXSPI_FLSHA1CR0', 0x402A8070: 'FLEXSPI_FLSHA1CR1', 0x402A8080: 'FLEXSPI_FLSHA1CR2',
    0x402A8094: 'FLEXSPI_FLSHCR4', 0x402A80C0: 'FLEXSPI_DLLACR',
}
BY_NAME = {v: k for k, v in NAMES.items()}

# the SDRAM's minimum timings, ns (Winbond W9825G6KH-6 datasheet, the -6 grade: 166 MHz at CL3)
SDRAM_MIN = {'tRP': 18, 'tRCD': 18, 'tRAS': 42, 'tRFC': 60}


def bits(v, hi, lo):
    return v >> lo & ((1 << (hi - lo + 1)) - 1)


def mhz(hz):
    return '%7.2f MHz' % (hz / 1e6) if hz else '    off    '


class Tree:
    """the clock tree from one set of register values {name: value}"""

    def __init__(self, r):
        self.r = r
        g = lambda name: r.get(name, 0)
        arm, sys_, usb1 = g('PLL_ARM'), g('PLL_SYS'), g('PLL_USB1')
        self.pll1 = self.pll(arm, arm >> 12 & 1 == 0, OSC * bits(arm, 6, 0) / 2)
        num, den = bits(g('PLL_SYS_NUM'), 29, 0), bits(g('PLL_SYS_DENOM'), 29, 0)
        self.pll2 = self.pll(sys_, sys_ >> 12 & 1 == 0, OSC * (22 if sys_ & 1 else 20) + (OSC * num / den if den else 0))
        self.pll3 = self.pll(usb1, usb1 >> 12 & 1 == 1, OSC * (22 if usb1 >> 1 & 1 else 20))
        self.pfd2 = [self.pfd(self.pll2, g('PFD_528'), n) for n in range(4)]
        ccsr = g('CCM_CCSR')
        self.pll3_sw = OSC if ccsr & 1 else self.pll3
        self.pfd3 = [self.pfd(self.pll3_sw, g('PFD_480'), n) for n in range(4)]

        cacrr, cbcdr, cbcmr, cscmr1 = g('CCM_CACRR'), g('CCM_CBCDR'), g('CCM_CBCMR'), g('CCM_CSCMR1')
        self.arm_podf = bits(cacrr, 2, 0) + 1
        pre_sel = bits(cbcmr, 19, 18)
        pre_src = ['PLL2', 'PLL2 PFD2', 'PLL2 PFD0', 'PLL1 / %d (ARM_PODF)' % self.arm_podf][pre_sel]
        pre = [self.pll2, self.pfd2[2], self.pfd2[0], self.pll1 / self.arm_podf][pre_sel]
        c2_sel = bits(cbcmr, 13, 12)
        c2 = [self.pll3_sw, OSC, OSC, 0][c2_sel] / (bits(cbcdr, 29, 27) + 1)
        on_clk2 = cbcdr >> 25 & 1
        self.periph = c2 if on_clk2 else pre
        self.periph_src = ('periph_clk2 (%s / %d)' % (['pll3_sw_clk', 'the crystal', 'PLL2 bypass', '?'][c2_sel],
                                                      bits(cbcdr, 29, 27) + 1)) if on_clk2 else 'pre_periph_clk = ' + pre_src
        self.ahb_podf, self.ipg_podf = bits(cbcdr, 12, 10) + 1, bits(cbcdr, 9, 8) + 1
        self.core = self.periph / self.ahb_podf
        self.ipg = self.core / self.ipg_podf

        alt, alt_sel = cbcdr >> 6 & 1, cbcdr >> 7 & 1
        self.semc_pre = (self.pfd3[1] if alt_sel else self.pfd2[2]) if alt else self.periph
        self.semc_pre_src = (('PLL3 PFD1' if alt_sel else 'PLL2 PFD2') + ' (SEMC_ALT_CLK)') if alt else 'periph_clk (the core\'s)'
        self.semc_podf = bits(cbcdr, 18, 16) + 1
        self.semc = self.semc_pre / self.semc_podf
        self.semc_on_core = not alt

        f_sel = bits(cscmr1, 30, 29)
        self.flexspi_src = ['semc_clk_root_pre (%s)' % self.semc_pre_src, 'pll3_sw_clk', 'PLL2 PFD2', 'PLL3 PFD0'][f_sel]
        self.flexspi_podf = bits(cscmr1, 25, 23) + 1
        self.flexspi = [self.semc_pre, self.pll3_sw, self.pfd2[2], self.pfd3[0]][f_sel] / self.flexspi_podf
        self.flexspi_on_core = f_sel == 0 and self.semc_on_core
        self.vdd_soc = 800 + 25 * bits(g('DCDC_REG3'), 4, 0)

    @staticmethod
    def pll(reg, powered, hz):
        if not reg >> 13 & 1:                   # ENABLE, the output gate
            return 0
        if reg >> 16 & 1:                       # BYPASS
            return OSC if bits(reg, 15, 14) == 0 else 0
        return hz if powered else 0

    @staticmethod
    def pfd(parent, reg, n):
        b = reg >> 8 * n & 0xFF
        frac = b & 0x3F
        return 0 if b & 0x80 or frac < 12 else parent * 18 / frac

    def show(self, title):
        print(title)
        print('   PLL1 (ARM)  %s    PLL2 (SYS) %s    PLL3 (USB1) %s' % (mhz(self.pll1), mhz(self.pll2), mhz(self.pll3)))
        print('   PLL2 PFD0-3', ' '.join(mhz(x) for x in self.pfd2))
        print('   PLL3 PFD0-3', ' '.join(mhz(x) for x in self.pfd3))
        print('   periph_clk  %s  from %s' % (mhz(self.periph), self.periph_src))
        print('   core (AHB)  %s  periph_clk / %d;  IPG %s (/ %d)' % (mhz(self.core), self.ahb_podf, mhz(self.ipg),
                                                                       self.ipg_podf))
        print('   SEMC        %s  %s / %d' % (mhz(self.semc), self.semc_pre_src, self.semc_podf))
        print('   FlexSPI     %s  %s / %d' % (mhz(self.flexspi), self.flexspi_src, self.flexspi_podf))
        print('   VDD_SOC     %d mV (DCDC_REG3.TRG %#x)' % (self.vdd_soc, bits(self.r.get('DCDC_REG3', 0), 4, 0)))

    def sdram(self):
        """the SDRAM timings the SEMC was given, in cycles and in ns at its clock"""
        cr0, cr1 = self.r.get('SEMC_SDRAMCR0', 0), self.r.get('SEMC_SDRAMCR1', 0)
        print('SDRAM (SEMC_SDRAMCR0 %08X, CR1 %08X):' % (cr0, cr1))
        print('   port %d bits, burst %d, columns %d, CAS latency %d' % (
            16 if cr0 & 1 else 8, 1 << bits(cr0, 6, 4), [12, 11, 10, 9][bits(cr0, 9, 8)],
            max(1, bits(cr0, 11, 10))))
        if not self.semc:
            return
        ns = 1e9 / self.semc
        t = {'tRP': bits(cr1, 3, 0) + 1, 'tRCD': bits(cr1, 7, 4) + 1, 'tRFC': bits(cr1, 12, 8) + 1,
             'tWR': bits(cr1, 15, 13) + 1, 'tCKE': bits(cr1, 19, 16) + 1, 'tRAS': bits(cr1, 23, 20) + 1}
        line = []
        for k, c in t.items():
            s = '%s %d clk = %.1f ns' % (k, c, c * ns)
            if k in SDRAM_MIN:
                s += ' (min %d%s)' % (SDRAM_MIN[k], '' if c * ns >= SDRAM_MIN[k] else ', SHORT')
            line.append(s)
        print('   ' + '\n   '.join(line))


def show(st, save=None):
    regs = {NAMES.get(a, '%08X' % a): v for a, v in st['regs'].items()}
    if not regs:
        sys.exit('the pedal did not read the clock registers (the simulator?)')
    boot = Tree({k: v[0] for k, v in regs.items()})
    now = Tree({k: v[1] for k, v in regs.items()})
    print('core measured: %s at start-up, %s now\n' % (mhz(st['boot_hz']).strip(), mhz(st['core_hz']).strip()))
    boot.show('as the bootloader left it (before clock.c):')
    print()
    now.show('now:')
    print()
    now.sdram()
    print('\nregisters:')
    for a in sorted(st['regs']):
        b, v = st['regs'][a]
        print('   %08X %-18s %08X %s' % (a, NAMES.get(a, ''), b, '' if b == v else '-> %08X' % v))
    print('\nthe pedal\'s own decoding:\n' + st['diag'])
    print('SEMC follows the core:    %s' % ('YES: an overclock raises the SDRAM clock too' if now.semc_on_core else 'no'))
    print('FlexSPI follows the core: %s' % ('YES' if now.flexspi_on_core else 'no'))
    if now.semc_on_core:
        for target in (696e6, 720e6):
            print('   core %d MHz -> SEMC %.1f MHz' % (target / 1e6, target * now.ahb_podf / now.semc_podf))
    if save:
        with open(save, 'w') as f:
            json.dump({'boot_hz': st['boot_hz'], 'core_hz': st['core_hz'],
                       'regs': {'%08X' % a: ['%08X' % b, '%08X' % v] for a, (b, v) in st['regs'].items()},
                       'diag': st['diag']}, f, indent=1)
        print('\nsaved to', save)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--emu', nargs=2, metavar=('FW', 'ELF'), help='the firmware in the emulator')
    ap.add_argument('--save', metavar='FILE', help='the raw registers to a JSON file')
    a = ap.parse_args()
    from waveod_studio.protocol import Pedal
    if a.emu:
        from waveod_studio.emulated import EmuTransport
        t = EmuTransport(*a.emu)
        p = Pedal(transport=t, timeout=20)
        show(p.clocks(), a.save)
        if t.w.b.faults:
            print('\nemulator faults:', *t.w.b.faults, sep='\n  ')
            sys.exit(1)
        return
    with Pedal() as p:
        info = p.info()
        if info['protocol'] < 20:
            sys.exit('the pedal speaks protocol %d; the clocks need 20' % info['protocol'])
        show(p.clocks(), a.save)


if __name__ == '__main__':
    main()
