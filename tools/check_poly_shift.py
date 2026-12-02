"""Poly Shift (src/blocks/poly_shift.c, docs/poly_shift.md) as an ARM module against its PC build.

    python tools/check_poly_shift.py [--di FILE.wav|.f32] [--seconds 4] [--count 200]

1. The block is built as a module (tools/wvfx.py build) and for the PC (tools/circuits/wvfx_host.c). Both run the
   same signal block by block, with the same knob changes (intervals in the three set-ups of the engine, a pedal
   sweep, the Response changed while it plays, bypass). Pass: the module's output is the PC build's bit for bit,
   and finite.
2. The pitch: a tone of 220 Hz at each interval comes out within 3 cents of 220 x 2^(st / 12), at the input's
   level within 1 dB.
3. The cost in Unicorn (median, the largest, an M7 cycle estimate). On the pedal: tools/bench.py
   src/blocks/poly_shift.c@0=100,1=12 (docs/poly_shift.md has the numbers).
"""
import argparse
import os
import subprocess
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
OUT = os.path.join(ROOT, 'out', 'poly_shift')
FS = 44100
FRAMES = 64
sys.path.insert(0, HERE)
import check_pitch_pedal as cpp                                     # noqa: E402
import wvbuild                                                      # noqa: E402

K_PEDAL, K_TOE, K_HEEL, K_RISE, K_FALL, K_MIX, K_LEVEL, K_RESP = range(8)
DEFAULTS = [0.0, 12.0, 0.0, 0.0, 0.0, 100.0, 0.0, 1.0]


def knobs(**kw):
    k = DEFAULTS + [0.0] * (15 - len(DEFAULTS))
    names = {'pedal': K_PEDAL, 'toe': K_TOE, 'heel': K_HEEL, 'rise': K_RISE, 'fall': K_FALL, 'mix': K_MIX,
             'level': K_LEVEL, 'resp': K_RESP}
    for n, v in kw.items():
        k[names[n]] = float(v)
    return k


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--di')
    ap.add_argument('--seconds', type=float, default=4.0)
    ap.add_argument('--count', type=int, default=200)
    a = ap.parse_args()
    os.makedirs(OUT, exist_ok=True)
    cpp.OUT = OUT
    src = os.path.join(ROOT, 'src', 'blocks', 'poly_shift.c')
    elf = os.path.join(ROOT, 'out', 'fx', 'poly_shift.elf')
    os.makedirs(os.path.dirname(elf), exist_ok=True)
    subprocess.run([sys.executable, os.path.join(HERE, 'wvfx.py'), 'build', src, '-o', elf], check=True)
    exe = os.path.join(OUT, 'poly_shift_host.exe')
    wvbuild.host_compile(exe, [os.path.join(HERE, 'circuits', 'wvfx_host.c')],
                         ['-I', os.path.join(ROOT, 'src'), '-DWVFX_SRC="../../src/blocks/poly_shift.c"',
                          '-DWVFX_DESC=poly_shift_block'])
    x = cpp.load_di(a.di, a.seconds)
    nb = len(x) // FRAMES
    x = x[:nb * FRAMES]

    # 1. ARM = PC
    third = nb // 3
    sweep = {b: {K_PEDAL: 100.0 * min(1.0, (b - third // 2) / max(1, third))} for b in range(third // 2, third * 3 // 2, 2)}
    resp = {0: {K_RESP: 0.0}, third: {K_RESP: 2.0}, 2 * third: {K_RESP: 1.0}}
    cases = [
        ('Toe +12, pedal down', knobs(pedal=100), None, None),
        ('Toe -12, pedal down', knobs(pedal=100, toe=-12), None, None),
        ('Toe +24, pedal down, Fast', knobs(pedal=100, toe=24, resp=0), None, None),
        ('Toe +7, Heel -5, pedal 50, Smooth', knobs(pedal=50, toe=7, heel=-5, resp=2), None, None),
        ('pedal sweep to +12', knobs(), sweep, None),
        ('pedal sweep to -24, Rise / Fall 300', knobs(toe=-24, rise=300, fall=300), sweep, None),
        ('Response changed while playing', knobs(pedal=100, toe=7), resp, None),
        ('Mix 50, Level -6, bypass 1..2 s', knobs(pedal=100, toe=5, mix=50, level=-6), None,
         (int(1.0 * FS / FRAMES), int(2.0 * FS / FRAMES))),
    ]
    for name, k0, at, byp in cases:
        yp = cpp.run_pc(exe, x, k0, at, byp)
        ya, _, _ = cpp.run_arm(elf, x, k0, at, byp)
        same = ya.shape == yp.shape and np.array_equal(ya, yp)
        fin = bool(np.all(np.isfinite(yp)))
        rms = 20 * np.log10(np.sqrt(np.mean(yp.astype(np.float64) ** 2)) + 1e-12)
        cpp.check(same and fin, '%-40s ARM = PC %s, %.1f dBFS RMS' % (name, 'bit for bit' if same else 'DIFFERS', rms))
        if byp:
            b0, b1 = byp[0] * FRAMES, byp[1] * FRAMES
            mid = slice(b0 + 1024, b1)
            cpp.check(np.array_equal(yp[mid], x[mid]), '%-40s bypassed it passes the signal' % name)

    # a tone gliding three semitones up and down through a tier's edge (538.6 Hz): the partial changes tiers
    t = np.arange(3 * FS) / FS
    semis = 3.0 * np.sin(2 * np.pi * 0.7 * t)
    g = 0.2 * np.sin(2 * np.pi * np.cumsum(538.6 * 2 ** (semis / 12)) / FS)
    g = np.stack([g, g], 1).astype(np.float32)[:len(g) // FRAMES * FRAMES]
    for name, k0 in (('a tone gliding through an edge, +7', knobs(pedal=100, toe=7)),
                     ('a tone gliding through an edge, -5', knobs(pedal=100, toe=-5))):
        yp = cpp.run_pc(exe, g, k0)
        ya, _, _ = cpp.run_arm(elf, g, k0)
        same = ya.shape == yp.shape and np.array_equal(ya, yp)
        cpp.check(same and bool(np.all(np.isfinite(yp))), '%-40s ARM = PC %s' % (name, 'bit for bit' if same else 'DIFFERS'))

    # 2. the pitch and the level of a tone
    t = np.arange(3 * FS) / FS
    tone = sum(0.2 / h * np.sin(2 * np.pi * 220.0 * h * t) for h in range(1, 6))
    tone = np.stack([tone, tone], 1).astype(np.float32)
    lin = 20 * np.log10(np.sqrt(np.mean(tone[FS:, 0].astype(np.float64) ** 2)))
    for st in (-24, -12, -7, -5, 3, 7, 12, 19, 24):
        y = cpp.run_pc(exe, tone, knobs(pedal=100, toe=st))[:, 0].astype(np.float64)
        f = cpp.peak_hz(y)
        want = 220.0 * 2.0 ** (st / 12)
        c = 1200 * np.log2(f / want)
        lv = 20 * np.log10(np.sqrt(np.mean(y[FS:] ** 2)) + 1e-12) - lin
        cpp.check(abs(c) < 3.0 and abs(lv) < 1.0,
                  'pitch %+3d st: %.2f Hz (want %.2f, %+.2f cents), level %+.2f dB' % (st, f, want, c, lv))

    # 3. the cost
    for name, k0 in (('+12', knobs(pedal=100)), ('+24', knobs(pedal=100, toe=24)), ('-12', knobs(pedal=100, toe=-12))):
        _, costs, r = cpp.run_arm(elf, x[:a.count * FRAMES], k0, count=a.count, profile=True)
        cs = sorted(costs)
        cyc = cpp.estimate(r, len(costs))
        print('cost  %-5s median %d, largest %d instructions per block; ~%.0f M7 cycles (%.1f %% of a block)' % (
            name, cs[len(cs) // 2], cs[-1], cyc, 100 * cyc / (600e6 * FRAMES / FS)))
    # the blocks that do more than play: switched on again (the engine starts from silence), another set-up (the
    # windows copied again): Response changed, Toe moved across +12
    n = min(a.count, 160)
    ev = {100: {K_RESP: 2.0}, 130: {K_TOE: 24.0}}
    _, costs, _ = cpp.run_arm(elf, x[:n * FRAMES], knobs(pedal=100), ev, (40, 70), count=n, profile=True)
    med = sorted(costs[110:130])[10]
    print('cost  switched on again: %d instructions in that block; Response changed: %d; Toe across +12: %d '
          '(a block while playing: median %d)' % (costs[70], costs[100], costs[130], med))
    if cpp.FAILED:
        sys.exit('%d failed' % len(cpp.FAILED))
    print('all passed')


if __name__ == '__main__':
    main()
