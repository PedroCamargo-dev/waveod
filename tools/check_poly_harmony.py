"""Poly Harmony (src/blocks/poly_harmony.c, docs/poly_harmony.md) as an ARM module against its PC build.

    python tools/check_poly_harmony.py [--di FILE.wav|.f32] [--seconds 4] [--count 200]

1. The block is built as a module (tools/wvfx.py build) and for the PC (tools/circuits/wvfx_host.c). Both run the
   same signal block by block, with the same knob changes (intervals turned, which changes the tiers' output
   rates; voices panned apart and back, which starts and stops the second synthesis; Formant; the Response;
   bypass). Pass: the module's output is the PC build's bit for bit, and finite.
2. The intervals: a tone of 220 Hz at -24 .. +24 st comes out within 3 cents.
3. The formant correction: a harmonic tone through resonances at 800 and 2400 Hz, a fifth up. On: the envelope's
   peak stays near the input's; Off: it moves with the partials.
4. The cost in Unicorn (median, the largest, an M7 cycle estimate). On the pedal: tools/bench.py
   src/blocks/poly_harmony.c.
"""
import argparse
import os
import subprocess
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
OUT = os.path.join(ROOT, 'out', 'poly_harmony')
FS = 44100
FRAMES = 64
sys.path.insert(0, HERE)
import check_pitch_pedal as cpp                                     # noqa: E402
import wvbuild                                                      # noqa: E402

(K_DRY, K_V1_ST, K_V1_CT, K_V1_LV, K_V1_PAN, K_V2_ST, K_V2_CT, K_V2_LV, K_V2_PAN, K_FORMANT,
 K_LEVEL, K_RESP) = range(12)
DEFAULTS = [100.0, 7.0, 0.0, 70.0, 0.0, 12.0, 0.0, 0.0, 0.0, 1.0, 0.0, 1.0]
NAMES = {'dry': K_DRY, 'v1st': K_V1_ST, 'v1ct': K_V1_CT, 'v1': K_V1_LV, 'v1pan': K_V1_PAN, 'v2st': K_V2_ST,
         'v2ct': K_V2_CT, 'v2': K_V2_LV, 'v2pan': K_V2_PAN, 'formant': K_FORMANT, 'level': K_LEVEL, 'resp': K_RESP}


def knobs(**kw):
    k = DEFAULTS + [0.0] * (15 - len(DEFAULTS))
    for n, v in kw.items():
        k[NAMES[n]] = float(v)
    return k


def formant_tone(f0=110.0, secs=3.0):
    """a harmonic tone (all partials up to 6 kHz) through two resonances, 800 and 2400 Hz"""
    t = np.arange(int(secs * FS) // FRAMES * FRAMES) / FS
    y = np.zeros_like(t)
    for h in range(1, int(6000 / f0)):
        f = f0 * h
        a = 1.0 / (1.0 + ((f - 800.0) / 150.0) ** 2) + 0.5 / (1.0 + ((f - 2400.0) / 250.0) ** 2) + 0.02
        y += a * np.sin(2 * np.pi * f * t + 0.7 * h * h)
    y *= 0.2 / np.sqrt(np.mean(y ** 2))
    return np.stack([y, y], 1).astype(np.float32)


def envelope_peak(y, lo=500.0, hi=1700.0):
    """where the spectral envelope peaks in lo..hi: the frequency of the strongest partial there"""
    seg = y[FS:3 * FS]
    s = np.abs(np.fft.rfft(seg * np.hanning(len(seg))))
    f = np.fft.rfftfreq(len(seg), 1 / FS)
    sel = np.flatnonzero((f >= lo) & (f < hi))
    return f[sel[int(np.argmax(s[sel]))]]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--di')
    ap.add_argument('--seconds', type=float, default=4.0)
    ap.add_argument('--count', type=int, default=200)
    a = ap.parse_args()
    os.makedirs(OUT, exist_ok=True)
    cpp.OUT = OUT
    src = os.path.join(ROOT, 'src', 'blocks', 'poly_harmony.c')
    elf = os.path.join(ROOT, 'out', 'fx', 'poly_harmony.elf')
    os.makedirs(os.path.dirname(elf), exist_ok=True)
    subprocess.run([sys.executable, os.path.join(HERE, 'wvfx.py'), 'build', src, '-o', elf], check=True)
    exe = os.path.join(OUT, 'poly_harmony_host.exe')
    wvbuild.host_compile(exe, [os.path.join(HERE, 'circuits', 'wvfx_host.c')],
                         ['-I', os.path.join(ROOT, 'src'), '-DWVFX_SRC="../../src/blocks/poly_harmony.c"',
                          '-DWVFX_DESC=poly_harmony_block'])
    x = cpp.load_di(a.di, a.seconds)
    nb = len(x) // FRAMES
    x = x[:nb * FRAMES]

    # 1. ARM = PC
    q = nb // 4
    turns = {q: {K_V1_ST: -12.0, K_V2_LV: 60.0}, 2 * q: {K_FORMANT: 0.0, K_V1_ST: -24.0, K_V2_ST: 4.0},
             3 * q: {K_V1_LV: 0.0, K_FORMANT: 1.0, K_V2_CT: -12.0}}
    pans = {q: {K_V1_PAN: -100.0, K_V2_PAN: 100.0}, 2 * q: {K_V1_PAN: 0.0, K_V2_PAN: 0.0}, 3 * q: {K_V2_PAN: 40.0}}
    resp = {0: {K_RESP: 0.0}, q: {K_RESP: 2.0}, 3 * q: {K_RESP: 1.0}}
    one = {q: {K_V1_PAN: -30.0, K_V2_LV: 60.0, K_V2_PAN: 100.0}, 2 * q: {K_V2_PAN: -30.0},
           3 * q: {K_V2_LV: 0.0, K_V1_PAN: 50.0}}
    cases = [
        ('defaults (+7 at 70 %, Formant On)', knobs(), None, None),
        ('voices panned apart and back', knobs(v2=60, v2st=-5), pans, None),
        ('one voice panned, the other in and out', knobs(v1pan=-100), one, None),
        ('Response changed while playing', knobs(v2=60), resp, None),
        ('two voices, panned, Formant Off', knobs(v2=60, v1pan=-70, v2pan=80, formant=0, v2st=-5), None, None),
        ('intervals turned, voices, Formant', knobs(), turns, None),
        ('doubling: 0 st +8 ct, Dry 100', knobs(v1st=0, v1ct=8, v1=100), None, None),
        ('Level -6, bypass 1..2 s', knobs(level=-6), None, (int(1.0 * FS / FRAMES), int(2.0 * FS / FRAMES))),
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

    # 2. the intervals
    t = np.arange(3 * FS // FRAMES * FRAMES) / FS
    tone = sum(0.2 / h * np.sin(2 * np.pi * 220.0 * h * t) for h in range(1, 6))
    tone = np.stack([tone, tone], 1).astype(np.float32)
    for st in (-24, -12, -5, 3, 7, 12, 24):
        y = cpp.run_pc(exe, tone, knobs(dry=0, v1st=st, v1=100, formant=0))[:, 0].astype(np.float64)
        f = cpp.peak_hz(y)
        want = 220.0 * 2 ** (st / 12)
        c = 1200 * np.log2(f / want)
        cpp.check(abs(c) < 3.0, 'interval %+3d st: %.2f Hz (want %.2f, %+.2f cents)' % (st, f, want, c))

    # 3. the formant correction
    ft = formant_tone()
    f_in = envelope_peak(ft[:, 0].astype(np.float64))
    for fm, lo, hi in ((1, 700.0, 950.0), (0, 1050.0, 1350.0)):
        y = cpp.run_pc(exe, ft, knobs(dry=0, v1st=7, v1=100, formant=fm))[:, 0].astype(np.float64)
        f_out = envelope_peak(y)
        cpp.check(lo <= f_out <= hi, 'formant %s, +7 st: the envelope peak %.0f Hz (the input\'s %.0f; want %.0f..%.0f)'
                  % (('Off', 'On')[fm], f_out, f_in, lo, hi))

    # 4. the cost
    for name, k0 in (('1 voice, Formant On', knobs()), ('1 voice, Formant Off', knobs(formant=0)),
                     ('2 voices (+7, +12), On', knobs(v2=60)), ('2 voices (-12, +7), On', knobs(v2=60, v2st=-12))):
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
