"""Scale Harmony (src/blocks/scale_harmony.c, docs/scale_harmony.md) as an ARM module against its PC build.

    python tools/check_scale_harmony.py [--di FILE.wav|.f32] [--seconds 4] [--count 400]

1. The block is built as a module (tools/wvfx.py build) and for the PC (tools/circuits/wvfx_host.c). Both run the
   same signal block by block, with the same knob changes (key, scale and intervals turned, voices on and off,
   bypass). Pass: the module's output is the PC build's bit for bit, and finite.
2. The harmony: melodies of plucked harmonic tones (0.4 s a note) in several keys, scales and intervals, with a
   passing note outside the scale. Each note's voice (Dry 0) comes out within 10 cents of the note the scale gives
   (its strongest partial near it, over the note's middle). Also how long after each note starts the voice gets
   there (within 40 cents), the median and the largest.
3. The cost in Unicorn: the tracker alone, one and two voices (the DI from its second second). On the pedal:
   tools/bench.py src/blocks/scale_harmony.c.
"""
import argparse
import os
import subprocess
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
OUT = os.path.join(ROOT, 'out', 'scale_harmony')
FS = 44100
FRAMES = 64
sys.path.insert(0, HERE)
import check_pitch_pedal as cpp                                     # noqa: E402
import wvbuild                                                      # noqa: E402

(K_DRY, K_KEY, K_SCALE, K_V1_IV, K_V1_LV, K_V1_PAN, K_V2_IV, K_V2_LV, K_V2_PAN, K_LEVEL) = range(10)
DEFAULTS = [100.0, 0.0, 0.0, 8.0, 70.0, 0.0, 10.0, 0.0, 0.0, 0.0]
NAMES = {'dry': K_DRY, 'key': K_KEY, 'scale': K_SCALE, 'v1iv': K_V1_IV, 'v1': K_V1_LV, 'v1pan': K_V1_PAN,
         'v2iv': K_V2_IV, 'v2': K_V2_LV, 'v2pan': K_V2_PAN, 'level': K_LEVEL}
SCALES = [[0, 2, 4, 5, 7, 9, 11], [0, 2, 3, 5, 7, 8, 10], [0, 2, 3, 5, 7, 9, 10], [0, 1, 3, 5, 7, 8, 10],
          [0, 2, 4, 6, 7, 9, 11], [0, 2, 4, 5, 7, 9, 10], [0, 1, 3, 5, 6, 8, 10], [0, 2, 3, 5, 7, 8, 11],
          [0, 2, 3, 5, 7, 9, 11]]
SCALE_NAMES = ['Major', 'Minor', 'Dorian', 'Phrygian', 'Lydian', 'Mixolydian', 'Locrian', 'Harm Minor', 'Mel Minor']
STEPS = [-7, -6, -5, -4, -3, -2, -1, 1, 2, 3, 4, 5, 6, 7]
STEP_NAMES = ['-Oct', '-7th', '-6th', '-5th', '-4th', '-3rd', '-2nd', '+2nd', '+3rd', '+4th', '+5th', '+6th', '+7th',
              '+Oct']
KEYS = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B']
NOTE_S = 0.4


def knobs(**kw):
    k = DEFAULTS + [0.0] * (15 - len(DEFAULTS))
    for n, v in kw.items():
        k[NAMES[n]] = float(v)
    return k


def shift_of(note, key, scale, steps):
    sc = SCALES[scale]
    rel = (note - key) % 12
    i = max(j for j in range(7) if sc[j] <= rel)
    j, octv = i + steps, 0
    while j < 0:
        j, octv = j + 7, octv - 12
    while j > 6:
        j, octv = j - 7, octv + 12
    return sc[j] + octv - sc[i]


def hz(note):
    return 440.0 * 2 ** ((note - 69) / 12)


def melody(notes):
    """plucked harmonic tones, NOTE_S each"""
    n = int(NOTE_S * FS)
    t = np.arange(n) / FS
    y = []
    for m in notes:
        f = hz(m)
        v = sum(0.25 / h * np.exp(-t * (2.0 + 1.5 * h)) * np.sin(2 * np.pi * f * h * t + 0.3 * h)
                for h in range(1, int(8000 / f)))
        v[:44] *= np.linspace(0, 1, 44)
        y.append(v)
    y = np.concatenate(y)
    return np.stack([y, y], 1).astype(np.float32)


def strongest_near(seg, want):
    """the frequency of the strongest spectral peak within 3 semitones of want"""
    w = np.hanning(len(seg))
    s = np.abs(np.fft.rfft(seg * w, 16 * len(seg)))
    f = np.fft.rfftfreq(16 * len(seg), 1 / FS)
    m = (f > want * 2 ** (-3 / 12)) & (f < want * 2 ** (3 / 12))
    i = np.flatnonzero(m)[int(np.argmax(s[m]))]
    a, b, c = np.log(s[i - 1] + 1e-30), np.log(s[i] + 1e-30), np.log(s[i + 1] + 1e-30)
    return f[i] + 0.5 * (a - c) / (a - 2 * b + c) * (f[1] - f[0])


def settle(y, start, want):
    """ms after start until the voice's strongest partial near want is within 40 cents of it and stays: windows of
    eight of its periods (at least 512 samples), the time at a window's centre"""
    win = max(512, int(8 * FS / want))
    hop = 44
    last_bad = start - hop - win // 2
    pos = start - win // 2
    while pos + win <= start + int(0.35 * FS):
        f = strongest_near(y[max(0, pos):pos + win], want)
        if abs(1200 * np.log2(f / want)) > 40:
            last_bad = pos
        pos += hop
    return 1000.0 * (last_bad + hop + win // 2 - start) / FS


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--di')
    ap.add_argument('--seconds', type=float, default=4.0)
    ap.add_argument('--count', type=int, default=400)
    a = ap.parse_args()
    os.makedirs(OUT, exist_ok=True)
    cpp.OUT = OUT
    src = os.path.join(ROOT, 'src', 'blocks', 'scale_harmony.c')
    elf = os.path.join(ROOT, 'out', 'fx', 'scale_harmony.elf')
    os.makedirs(os.path.dirname(elf), exist_ok=True)
    subprocess.run([sys.executable, os.path.join(HERE, 'wvfx.py'), 'build', src, '-o', elf], check=True)
    exe = os.path.join(OUT, 'scale_harmony_host.exe')
    wvbuild.host_compile(exe, [os.path.join(HERE, 'circuits', 'wvfx_host.c')],
                         ['-I', os.path.join(ROOT, 'src'), '-DWVFX_SRC="../../src/blocks/scale_harmony.c"',
                          '-DWVFX_DESC=scale_harmony_block'])
    x = cpp.load_di(a.di, a.seconds)
    nb = len(x) // FRAMES
    x = x[:nb * FRAMES]

    # 1. ARM = PC
    q = nb // 4
    turns = {q: {K_KEY: 9.0, K_SCALE: 1.0, K_V2_LV: 60.0}, 2 * q: {K_V1_IV: 2.0, K_V2_IV: 13.0},
             3 * q: {K_V1_LV: 0.0, K_SCALE: 7.0}}
    cases = [
        ('defaults (+3rd at 70 %, C Major)', knobs(), None, None),
        ('two voices, panned, A Minor', knobs(key=9, scale=1, v2=60, v1pan=-70, v2pan=80, v2iv=5), None, None),
        ('key, scale, intervals, voices turned', knobs(), turns, None),
        ('Level -6, bypass 1..2 s', knobs(level=-6, v2=50), None, (int(1.0 * FS / FRAMES), int(2.0 * FS / FRAMES))),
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

    # 2. the harmony
    n = int(NOTE_S * FS)
    tests = [
        (0, 0, 8, [60, 62, 64, 65, 67, 69, 71, 72, 61, 60]),        # C Major, +3rd, a C# passing
        (9, 1, 5, [57, 59, 60, 62, 64, 65, 67, 69, 68, 57]),        # A Minor, -3rd, a G# passing
        (7, 5, 10, [55, 57, 59, 60, 62, 64, 65, 67]),               # G Mixolydian, +5th
        (2, 7, 11, [50, 52, 53, 55, 57, 58, 61, 62]),               # D Harm Minor, +6th
        (4, 0, 0, [52, 54, 56, 57, 59, 61, 63, 64]),                # E Major, -Oct
        (5, 4, 13, [65, 67, 69, 71, 72, 74, 76, 77]),               # F Lydian, +Oct
    ]
    sets, slow = [], []
    for key, scale, iv, notes in tests:
        y = cpp.run_pc(exe, melody(notes), knobs(dry=0, key=key, scale=scale, v1iv=iv, v1=100))[:, 0]
        y = y.astype(np.float64)
        errs, wrong = [], []
        for i, m in enumerate(notes):
            want = hz(m + shift_of(m, key, scale, STEPS[iv]))
            seg = y[i * n + int(0.15 * FS):i * n + int(0.35 * FS)]
            f = strongest_near(seg, want)
            c = 1200 * np.log2(f / want)
            errs.append(c)
            if abs(c) > 10:
                wrong.append('%d: %+.0f c' % (m, c))
            if i:
                st = settle(y, i * n, want)
                sets.append(st)
                if st > 60:
                    slow.append('%s %d->%d: %.0f ms' % (KEYS[key], notes[i - 1], m, st))
        cpp.check(not wrong, '%-2s %-10s %-4s %2d notes within 10 cents (worst %+.1f)%s' % (
            KEYS[key], SCALE_NAMES[scale], STEP_NAMES[iv], len(notes), max(errs, key=abs),
            '' if not wrong else ': ' + ', '.join(wrong)))
    sets.sort()
    print('time to the right note after a note change: median %.0f ms, largest %.0f ms%s'
          % (sets[len(sets) // 2], sets[-1], ''.join('\n      slow: ' + t for t in slow)))

    # 3. the cost
    xc = x[FS:FS + a.count * FRAMES] if len(x) >= FS + a.count * FRAMES else x[:a.count * FRAMES]
    for name, k0 in (('tracker only (voices 0)', knobs(v1=0)), ('1 voice +3rd', knobs()),
                     ('2 voices +3rd +5th', knobs(v2=60)), ('2 voices -Oct +3rd', knobs(v2=60, v2iv=0))):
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
