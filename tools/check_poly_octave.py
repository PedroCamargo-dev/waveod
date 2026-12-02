"""Poly Octave (src/blocks/poly_octave.c, docs/poly_octave.md) as an ARM module against its PC build.

    python tools/check_poly_octave.py [--di FILE.wav|.f32] [--seconds 4] [--count 200]

1. The block is built as a module (tools/wvfx.py build) and for the PC (tools/circuits/wvfx_host.c). Both run the
   same signal block by block, with the same knob changes (voices turned on and off while it plays, which changes
   the tiers' output rates; the Response; bypass). Pass: the module's output is the PC build's bit for bit, and
   finite.
2. Each voice alone (Dry 0): a tone of 220 Hz comes out within 3 cents of 220 x 2^(octaves), at the input's level
   within 1 dB.
3. The cost in Unicorn with 1, 2 and 4 voices (median, the largest, an M7 cycle estimate). On the pedal:
   tools/bench.py src/blocks/poly_octave.c.
"""
import argparse
import os
import subprocess
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
OUT = os.path.join(ROOT, 'out', 'poly_octave')
FS = 44100
FRAMES = 64
sys.path.insert(0, HERE)
import check_pitch_pedal as cpp                                     # noqa: E402
import wvbuild                                                      # noqa: E402

K_DRY, K_SUB2, K_SUB1, K_UP1, K_UP2, K_LEVEL, K_RESP = range(7)
DEFAULTS = [100.0, 0.0, 100.0, 0.0, 0.0, 0.0, 1.0]


def knobs(**kw):
    k = DEFAULTS + [0.0] * (15 - len(DEFAULTS))
    names = {'dry': K_DRY, 'sub2': K_SUB2, 'sub1': K_SUB1, 'up1': K_UP1, 'up2': K_UP2, 'level': K_LEVEL,
             'resp': K_RESP}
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
    src = os.path.join(ROOT, 'src', 'blocks', 'poly_octave.c')
    elf = os.path.join(ROOT, 'out', 'fx', 'poly_octave.elf')
    os.makedirs(os.path.dirname(elf), exist_ok=True)
    subprocess.run([sys.executable, os.path.join(HERE, 'wvfx.py'), 'build', src, '-o', elf], check=True)
    exe = os.path.join(OUT, 'poly_octave_host.exe')
    wvbuild.host_compile(exe, [os.path.join(HERE, 'circuits', 'wvfx_host.c')],
                         ['-I', os.path.join(ROOT, 'src'), '-DWVFX_SRC="../../src/blocks/poly_octave.c"',
                          '-DWVFX_DESC=poly_octave_block'])
    x = cpp.load_di(a.di, a.seconds)
    nb = len(x) // FRAMES
    x = x[:nb * FRAMES]

    # 1. ARM = PC
    q = nb // 5
    toggles = {q: {K_UP1: 60.0}, 2 * q: {K_UP2: 40.0, K_SUB2: 40.0}, 3 * q: {K_UP2: 0.0}, 4 * q: {K_UP1: 0.0, K_SUB1: 0.0}}
    resp = {0: {K_RESP: 0.0}, nb // 3: {K_RESP: 2.0}, 2 * nb // 3: {K_RESP: 1.0}}
    cases = [
        ('defaults (Dry 100, Sub 1 100)', knobs(), None, None),
        ('all voices 50, Dry 0', knobs(dry=0, sub2=50, sub1=50, up1=50, up2=50), None, None),
        ('voices on and off (the rates change)', knobs(), toggles, None),
        ('Response changed while playing', knobs(up1=50), resp, None),
        ('Level -6, bypass 1..2 s', knobs(level=-6, up1=50), None, (int(1.0 * FS / FRAMES), int(2.0 * FS / FRAMES))),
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

    # 2. the pitch and the level of each voice
    t = np.arange(3 * FS // FRAMES * FRAMES) / FS
    tone = sum(0.2 / h * np.sin(2 * np.pi * 220.0 * h * t) for h in range(1, 6))
    tone = np.stack([tone, tone], 1).astype(np.float32)
    lin = 20 * np.log10(np.sqrt(np.mean(tone[FS:, 0].astype(np.float64) ** 2)))
    for name, octv in (('sub2', -2), ('sub1', -1), ('up1', 1), ('up2', 2)):
        kw = dict(dry=0, sub1=0)
        kw[name] = 100
        y = cpp.run_pc(exe, tone, knobs(**kw))[:, 0].astype(np.float64)
        f = cpp.peak_hz(y)
        want = 220.0 * 2.0 ** octv
        c = 1200 * np.log2(f / want)
        lv = 20 * np.log10(np.sqrt(np.mean(y[FS:] ** 2)) + 1e-12) - lin
        cpp.check(abs(c) < 3.0 and abs(lv) < 1.0,
                  'pitch %-5s: %.2f Hz (want %.2f, %+.2f cents), level %+.2f dB' % (name, f, want, c, lv))

    # 3. the cost
    for name, k0 in (('1 voice (Sub 1)', knobs()), ('2 voices (Sub 1, Up 1)', knobs(up1=50)),
                     ('4 voices', knobs(sub2=50, up1=50, up2=50))):
        _, costs, r = cpp.run_arm(elf, x[:a.count * FRAMES], k0, count=a.count, profile=True)
        cs = sorted(costs)
        cyc = cpp.estimate(r, len(costs))
        print('cost  %-24s median %d, largest %d instructions per block; ~%.0f M7 cycles (%.1f %% of a block)' % (
            name, cs[len(cs) // 2], cs[-1], cyc, 100 * cyc / (600e6 * FRAMES / FS)))
    if cpp.FAILED:
        sys.exit('%d failed' % len(cpp.FAILED))
    print('all passed')


if __name__ == '__main__':
    main()
