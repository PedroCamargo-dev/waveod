"""Poly Organ (src/blocks/poly_organ.c, docs/poly_organ.md) as an ARM module against its PC build.

    python tools/check_poly_organ.py [--di FILE.wav|.f32] [--seconds 4] [--count 200]

1. The block is built as a module (tools/wvfx.py build) and for the PC (tools/circuits/wvfx_host.c). Both run the
   same signal block by block, with the same knob changes (drawbars pulled and pushed in, which changes the tiers'
   output rates; Tone, Attack, Sustain; bypass). Pass: the module's output is the PC build's bit for bit, and
   finite.
2. Each drawbar alone on a sine of 220 Hz: the output's strongest peak at the drawbar's multiple (110 Hz for 16'
   ... 1760 for 1'), within 3 cents, the power off it under -40 dB.
3. A chord (sines at 196, 247, 294 Hz) with 16' 8' 4': the power off the nine expected partials.
4. Sustain: a decaying tone (-15 dB a second) at Sustain 0 and 100: the organ's fall over 1.8 s.
5. A drawbar pulled and pushed in while a tone plays (1' and 2': the tiers go to four times and twice their
   rates and back): the largest step from one sample to the next around the changes against the steady sound's.
6. Attack through a tier's edge: a tone gliding from 240 to 300 Hz (the edge at 269 Hz) with Attack 200 ms keeps
   its level as with Attack 0 (the partial's level goes with it from one tier to the next).
7. The cost in Unicorn. On the pedal: tools/bench.py src/blocks/poly_organ.c.
"""
import argparse
import os
import subprocess
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
OUT = os.path.join(ROOT, 'out', 'poly_organ')
FS = 44100
FRAMES = 64
sys.path.insert(0, HERE)
import check_pitch_pedal as cpp                                     # noqa: E402
import wvbuild                                                      # noqa: E402

(K_DRY, K_16, K_513, K_8, K_4, K_223, K_2, K_135, K_113, K_1, K_TONE, K_ATTACK, K_RELEASE, K_SUSTAIN,
 K_LEVEL) = range(15)
DEFAULTS = [0.0, 8.0, 8.0, 8.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 50.0, 10.0, 150.0, 50.0, 0.0]
NAMES = {'dry': K_DRY, 'd16': K_16, 'd513': K_513, 'd8': K_8, 'd4': K_4, 'd223': K_223, 'd2': K_2, 'd135': K_135,
         'd113': K_113, 'd1': K_1, 'tone': K_TONE, 'attack': K_ATTACK, 'release': K_RELEASE, 'sustain': K_SUSTAIN,
         'level': K_LEVEL}
DRAWBARS = [('16\'', 0.5), ('5 1/3\'', 1.5), ('8\'', 1.0), ('4\'', 2.0), ('2 2/3\'', 3.0), ('2\'', 4.0),
            ('1 3/5\'', 5.0), ('1 1/3\'', 6.0), ('1\'', 8.0)]


def knobs(**kw):
    k = list(DEFAULTS)
    for n, v in kw.items():
        k[NAMES[n]] = float(v)
    return k


def only(d, **kw):
    """drawbar index d alone at 8"""
    k = knobs(**kw)
    for i in range(9):
        k[K_16 + i] = 8.0 if i == d else 0.0
    return k


def spectrum(y, t0=1.0, t1=3.0):
    seg = y[int(t0 * FS):int(t1 * FS)]
    w = np.hanning(len(seg))
    s = np.abs(np.fft.rfft(seg * w)) ** 2
    return np.fft.rfftfreq(len(seg), 1 / FS), s


def off_db(y, freqs, tol=0.012):
    """the power off the given frequencies (within tol relative, and 6 Hz) over the total, in dB"""
    f, s = spectrum(y)
    on = np.zeros(len(f), bool)
    for q in freqs:
        on |= np.abs(f - q) <= max(6.0, tol * q)
    m = f > 30
    return 10 * np.log10(s[m & ~on].sum() / s[m].sum() + 1e-20)


def stereo(x):
    return np.stack([x, x], 1).astype(np.float32)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--di')
    ap.add_argument('--seconds', type=float, default=4.0)
    ap.add_argument('--count', type=int, default=200)
    a = ap.parse_args()
    os.makedirs(OUT, exist_ok=True)
    cpp.OUT = OUT
    src = os.path.join(ROOT, 'src', 'blocks', 'poly_organ.c')
    elf = os.path.join(ROOT, 'out', 'fx', 'poly_organ.elf')
    os.makedirs(os.path.dirname(elf), exist_ok=True)
    subprocess.run([sys.executable, os.path.join(HERE, 'wvfx.py'), 'build', src, '-o', elf], check=True)
    exe = os.path.join(OUT, 'poly_organ_host.exe')
    wvbuild.host_compile(exe, [os.path.join(HERE, 'circuits', 'wvfx_host.c')],
                         ['-I', os.path.join(ROOT, 'src'), '-DWVFX_SRC="../../src/blocks/poly_organ.c"',
                          '-DWVFX_DESC=poly_organ_block'])
    x = cpp.load_di(a.di, a.seconds)
    nb = len(x) // FRAMES
    x = x[:nb * FRAMES]

    # 1. ARM = PC
    q = nb // 5
    turns = {q: {K_4: 6.0, K_16: 0.0, K_TONE: 80.0},                        # the highest tier at twice its rate
             2 * q: {K_ATTACK: 200.0, K_1: 5.0, K_SUSTAIN: 100.0},          # the others to four times theirs
             3 * q: {K_513: 0.0, K_8: 0.0, K_4: 0.0, K_1: 0.0, K_2: 8.0},   # back to twice
             4 * q: {K_2: 0.0, K_8: 8.0, K_RELEASE: 600.0}}                 # and to their own
    cases = [
        ('defaults (888 000 000)', knobs(), None, None),
        ('all drawbars, Tone 100, Sustain 0', knobs(d4=8, d223=8, d2=8, d135=8, d113=8, d1=8, tone=100, sustain=0),
         None, None),
        ('drawbars, Tone, Attack, Sustain turned', knobs(), turns, None),
        ('Dry 100 Level -6, bypass 1..2 s', knobs(dry=100, level=-6), None,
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

    # 2. each drawbar alone
    t = np.arange(4 * FS) / FS
    sine = stereo(0.1 * np.sin(2 * np.pi * 220.0 * t))
    for d, (nm, mult) in enumerate(DRAWBARS):
        y = cpp.run_pc(exe, sine, only(d, tone=100))[:, 0].astype(np.float64)
        f = cpp.peak_hz(y)
        want = 220.0 * mult
        c = 1200 * np.log2(f / want)
        pur = off_db(y, [want])
        cpp.check(abs(c) < 3.0 and pur < -40, 'drawbar %-7s %8.2f Hz (want %.0f, %+.2f cents), power off it %.1f dB' % (
            nm, f, want, c, pur))

    # 3. a chord
    chord = stereo(sum(0.06 * np.sin(2 * np.pi * f0 * t) for f0 in (196.0, 247.0, 294.0)))
    y = cpp.run_pc(exe, chord, knobs(d16=8, d513=0, d8=8, d4=8, tone=100))[:, 0].astype(np.float64)
    want = [f0 * m for f0 in (196.0, 247.0, 294.0) for m in (0.5, 1.0, 2.0)]
    pur = off_db(y, want)
    cpp.check(pur < -20, 'chord G B D, 16\' 8\' 4\': power off the 9 partials %.1f dB' % pur)

    # 4. Sustain
    dec = stereo(0.1 * np.sin(2 * np.pi * 220.0 * t) * 10 ** (-1.5 * t / 2.0))      # -15 dB a second
    for sus, lo, hi in ((0, 24.0, 29.0), (100, -2.0, 2.0)):
        y = cpp.run_pc(exe, dec, knobs(sustain=sus))[:, 0].astype(np.float64)
        l1 = np.sqrt(np.mean(y[int(0.3 * FS):int(0.5 * FS)] ** 2))
        l2 = np.sqrt(np.mean(y[int(2.1 * FS):int(2.3 * FS)] ** 2))
        fall = 20 * np.log10(l1 / l2)
        cpp.check(lo < fall < hi, 'Sustain %3d %%: the organ falls %.1f dB over 1.8 s (the input 27 dB)' % (sus, fall))

    # 5. drawbars pulled and pushed in while a tone plays
    for nm, kn in (('1\'', K_1), ('2\'', K_2)):
        b1, b2 = int(1.5 * FS / FRAMES), int(2.5 * FS / FRAMES)
        y = cpp.run_pc(exe, sine, only(2, tone=100, sustain=0), {b1: {kn: 8.0}, b2: {kn: 0.0}})[:, 0].astype(np.float64)
        d = np.abs(np.diff(y))
        steady_on = d[b1 * FRAMES + 16000:b2 * FRAMES - 64].max()
        worst = max(d[b * FRAMES - 64:b * FRAMES + 12000].max() for b in (b1, b2))
        cpp.check(worst < 1.2 * steady_on, '%-3s pulled at 1.5 s and pushed in at 2.5 s over 8\': the largest step around '
                  'the changes %.5f, in the steady sound with both %.5f' % (nm, worst, steady_on))

    # 6. Attack through a tier's edge
    n = int(3.0 * FS)
    g = np.clip((np.arange(n) / FS - 0.5) / 2.0, 0, 1)
    glide = stereo(0.1 * np.sin(2 * np.pi * np.cumsum(240.0 * (300.0 / 240.0) ** g) / FS))
    dips = []
    for att in (0, 200):
        y = cpp.run_pc(exe, glide, only(2, tone=100, sustain=0, attack=att, release=150))[:, 0].astype(np.float64)
        w = 441
        e = np.sqrt(np.mean(y[:len(y) // w * w].reshape(-1, w) ** 2, 1))[80:290]       # 0.8 .. 2.9 s
        dips.append(20 * np.log10(e.min() / np.median(e)))
    cpp.check(dips[1] > dips[0] - 2.0 and dips[1] > -6.0, 'a tone gliding through the edge at 269 Hz: its level dips '
              '%.1f dB with Attack 0, %.1f dB with Attack 200 ms' % (dips[0], dips[1]))

    # 7. the cost
    xc = x[FS:FS + a.count * FRAMES] if len(x) >= FS + a.count * FRAMES else x[:a.count * FRAMES]
    for name, k0 in (('defaults (888 000 000)', knobs()), ('8\' only', only(2)),
                     ('all nine', knobs(d4=8, d223=8, d2=8, d135=8, d113=8, d1=8))):
        _, costs, r = cpp.run_arm(elf, xc, k0, count=a.count, profile=True)
        cs = sorted(costs)
        cyc = cpp.estimate(r, len(costs))
        print('cost  %-24s median %d, largest %d instructions per block; ~%.0f M7 cycles (%.1f %% of a block)' % (
            name, cs[len(cs) // 2], cs[-1], cyc, 100 * cyc / (600e6 * FRAMES / FS)))
    if cpp.FAILED:
        sys.exit('%d failed' % len(cpp.FAILED))
    print('all passed')


if __name__ == '__main__':
    main()
