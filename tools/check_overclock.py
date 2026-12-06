"""The CPU overclock (GLOBAL > SISTEMA > CLOCK DA CPU, protocol 9 cpu_clock) in the emulator.

    python tools/check_overclock.py FIRMWARE.bin [--elf FW.elf]

  - start-up at 600 MHz: PLL1 1200 MHz / 2, VDD_SOC 1.275 V, SysTick every 600 000 cycles, the knobs' ADC at IPG / 2;
  - cpu_clock 2 (720 MHz) through protocol 9: PLL1 720 MHz / 1, 1.35 V, SysTick 720 000, ADC at IPG / 4; the
    experimental 3 (792 MHz, 1.40 V) and 4 (816 MHz, 1.425 V) the same way; back to 600 MHz the same way;
  - a crash with 720 MHz on (an undefined instruction put in the main loop): the record keeps the clock, the
    next start-up runs at 600 MHz with cpu_clock 0 stored;
  - a reset by the chip's watchdog (no record) with 720 MHz chosen: the same.
The emulator has no clock: the measured core stays 600 MHz there; what is checked is what the firmware writes.
"""
import argparse
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..', 'studio'))
import check_editor as ce
import emu
from waveod_studio.usb import htmidi
from waveod_studio.protocol import Pedal
from waveod_studio.emulated import EmuTransport

ce.htmidi = htmidi
PLL_ARM, CACRR, CBCDR, DCDC_REG3 = 0x400d8000, 0x400fc010, 0x400fc014, 0x4008000c
SYST_RVR, ADC1_CFG, LPGPR3 = 0xe000e014, 0x400c4044, 0x400d410c

failed = 0


def check(ok, what):
    global failed
    print('%s  %s' % ('ok  ' if ok else 'FAIL', what))
    failed += not ok


class Attached(ce.Waveod):
    """check_editor's pedal over a board that already exists (after a warm reset)"""

    def __init__(self, b):
        self.b = b
        b.pots.update(EXP1=220 << 4, EXP2=220 << 4)
        u = self.u = b.usb
        u.bus_reset()
        setup = lambda *a: struct.pack('<BBHHH', *a)
        assert u.control(setup(0x00, 5, 7, 0, 0)) == b''
        assert u.control(setup(0x00, 9, 1, 0, 0)) == b''
        self.stream = bytearray()
        self.rx = htmidi.Reassembler()
        self.phase = 0
        b.run_ms(800)
        self.collect()


def pedal(w):
    t = EmuTransport.__new__(EmuTransport)
    t.ce, t.w, t.stream = ce, w, bytearray()
    return Pedal(transport=t, timeout=20)


def clocks(b):
    r = b.regs
    return dict(div=r.get(PLL_ARM, 0) & 0x7f, podf=(r.get(CACRR, 0) & 7) + 1, ipg=((r.get(CBCDR, 0) >> 8) & 3) + 1,
                trg=r.get(DCDC_REG3, 0) & 0x1f, systick=r.get(SYST_RVR, 0) + 1, adiv=1 << ((r.get(ADC1_CFG, 0) >> 5) & 3))


def expect(b, mhz, what, measured=None):
    c = clocks(b)
    if measured:                                # at start-up SysTick follows the measured core (595 MHz here)
        c['systick'] = 600000 if abs(c['systick'] - measured // 1000) <= 1 else c['systick']
    want = {600: dict(div=100, podf=2, ipg=4, trg=0x13, systick=600000, adiv=2),
            720: dict(div=60, podf=1, ipg=4, trg=0x16, systick=720000, adiv=4),
            792: dict(div=66, podf=1, ipg=4, trg=0x18, systick=792000, adiv=4),
            816: dict(div=68, podf=1, ipg=4, trg=0x19, systick=816000, adiv=4)}[mhz]
    check(c == want, '%s: %d MHz %s' % (what, mhz, '' if c == want else 'got %s, want %s' % (c, want)))


def reboot(w, fw, elf, why):
    b = w.b
    if why == 'RTWDOG':                         # the chip's watchdog: no record, only the reset status
        b.regs[emu.SRC_SRSR] = b.regs.get(emu.SRC_SRSR, 0) | 0x80
        b.reset_req = 'RTWDOG'
    nb = emu.warm_reset(b, fw, elf, 400)
    return Attached(nb)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('fw')
    ap.add_argument('--elf')
    a = ap.parse_args()
    elf = a.elf or os.path.splitext(a.fw)[0] + '.elf'
    w = ce.Waveod(a.fw, elf)
    p = pedal(w)
    s = p.settings()
    check('cpu_clock' in s and s['cpu_clock']['value'] == 0 and s['cpu_clock']['max'] == 4,
          'protocol 9 offers cpu_clock 0..4, at 0')
    expect(w.b, 600, 'start-up', p.clocks()['core_hz'])

    p.set_settings({'cpu_clock': 2})
    expect(w.b, 720, 'cpu_clock 2')
    p.set_settings({'cpu_clock': 3})
    expect(w.b, 792, 'cpu_clock 3')
    p.set_settings({'cpu_clock': 4})
    expect(w.b, 816, 'cpu_clock 4')
    p.set_settings({'cpu_clock': 0})
    expect(w.b, 600, 'cpu_clock 0 again')

    # a crash at 720 MHz
    p.set_settings({'cpu_clock': 2})
    w.b.run_ms(2600)                            # stored 2 s after the change (settings_poll)
    step = w.b.sym('ui_tick') & ~1             # the main loop's (app_step is inlined)
    w.b.uc.mem_write(step, b'\xfe\xde')         # UDF: the main loop faults
    w.b.uc.ctl_flush_tb()
    w.b.run_ms(50)
    rec = w.b.regs.get(LPGPR3, 0)
    check(w.b.reset_req == 'AIRCR' and (rec >> 8) & 7 == 2,
          'the crash record keeps the clock (reset %s, record word 3 %08X)' % (w.b.reset_req, rec))
    w = reboot(w, a.fw, elf, 'AIRCR')
    p = pedal(w)
    expect(w.b, 600, 'after the crash', p.clocks()['core_hz'])
    check(p.settings()['cpu_clock']['value'] == 0, 'after the crash: cpu_clock 0')
    w.b.run_ms(2600)

    # the chip's watchdog with 720 MHz chosen
    p.set_settings({'cpu_clock': 2})
    w.b.run_ms(2600)
    w = reboot(w, a.fw, elf, 'RTWDOG')
    p = pedal(w)
    expect(w.b, 600, 'after the chip\'s watchdog', p.clocks()['core_hz'])
    check(p.settings()['cpu_clock']['value'] == 0, 'after the chip\'s watchdog: cpu_clock 0')

    # a clean warm start with 720 MHz chosen keeps it
    p.set_settings({'cpu_clock': 2})
    w.b.run_ms(2600)
    w.b.reset_req = 'AIRCR'
    w = reboot(w, a.fw, elf, 'AIRCR')
    p = pedal(w)
    expect(w.b, 720, 'a restart without a crash')
    check(p.settings()['cpu_clock']['value'] == 2, 'a restart without a crash: cpu_clock 2 kept')

    check(not w.b.faults, 'no emulator faults %s' % (w.b.faults or ''))
    print('%d failed' % failed)
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
