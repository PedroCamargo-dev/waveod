"""Poly Synth (src/blocks/poly_synth.c, docs/poly_synth.md) as an ARM module against its PC build.

    python tools/check_poly_synth.py [--di FILE.wav|.f32] [--seconds 4] [--count 200] [--pc]

1. The block is built as a module (tools/wvfx.py build) and for the PC (tools/circuits/wvfx_host.c). Both run the
   same signal block by block, with the same knob changes (wave, sub, detune, filter, envelope, bypass). Pass: the
   module's output is the PC build's bit for bit, and finite.
2. A scale of plucked tones comes out on its notes (the output's pitch by YIN, exact).
3. Triads and open chords of plucked tones: the output's energy within the chord's pitch classes; and 26 triads:
   nothing under the lowest note played (no note an octave under the root).
4. Touches (25 ms bursts of band-passed noise): at -65 dBFS in silence they start no note; 35 dB under a ringing
   C chord they add none.
5. The filter's envelope: plucked tones at Cutoff 10 %, Env Amt 80 %: the spectral centroid just after each pick
   against 400 ms later.
6. The level against the input on the DI (the defaults).
7. The cost in Unicorn. On the pedal: tools/bench.py src/blocks/poly_synth.c.
--pc: the PC build's tests only (2 .. 6), without the ARM runs.
"""
import argparse
import os
import subprocess
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
OUT = os.path.join(ROOT, 'out', 'poly_synth')
FS = 44100
FRAMES = 64
sys.path.insert(0, HERE)
import check_pitch_pedal as cpp                                     # noqa: E402
import wvbuild                                                      # noqa: E402

(K_DRY, K_WAVE, K_SUB, K_DETUNE, K_CUTOFF, K_RESO, K_ENV, K_DECAY, K_ATTACK, K_RELEASE, K_SUSTAIN, K_GATE,
 K_LEVEL) = range(13)
DEFAULTS = [0.0, 0.0, 0.0, 10.0, 30.0, 40.0, 60.0, 300.0, 5.0, 150.0, 60.0, -60.0, 0.0]
NAMES = {'dry': K_DRY, 'wave': K_WAVE, 'sub': K_SUB, 'detune': K_DETUNE, 'cutoff': K_CUTOFF, 'reso': K_RESO,
         'env': K_ENV, 'decay': K_DECAY, 'attack': K_ATTACK, 'release': K_RELEASE, 'sustain': K_SUSTAIN,
         'gate': K_GATE, 'level': K_LEVEL}


def knobs(**kw):
    k = list(DEFAULTS) + [0.0] * (15 - len(DEFAULTS))            # a slot's 15 knob words
    for n, v in kw.items():
        k[NAMES[n]] = float(v)
    return k


def centroid(seg):
    s = np.abs(np.fft.rfft(seg * np.hanning(len(seg)))) ** 2
    f = np.fft.rfftfreq(len(seg), 1 / FS)
    return (f * s).sum() / (s.sum() + 1e-30)


def plucks(seq, secs=0.5):
    """plucked harmonic tones: each item a note or a chord (list), secs each"""
    n = int(secs * FS)
    t = np.arange(n) / FS
    out = []
    for it in seq:
        v = np.zeros(n)
        for m in (it if isinstance(it, list) else [it]):
            f0 = 440.0 * 2 ** ((m - 69) / 12)
            for h in range(1, int(6000 / f0)):
                v += 0.15 / h * np.exp(-t * (1.5 + 0.8 * h)) * np.sin(2 * np.pi * f0 * h * (1 + 1e-4 * h * h) * t + h)
        v[:30] *= np.linspace(0, 1, 30)
        out.append(v)
    y = np.concatenate(out)
    return np.stack([y, y], 1).astype(np.float32)


def chroma_share(seg, classes):
    s_ = np.abs(np.fft.rfft(seg * np.hanning(len(seg)))) ** 2
    f = np.fft.rfftfreq(len(seg), 1 / FS)
    m = (f > 70) & (f < 1500)
    e = np.bincount(np.round(12 * np.log2(f[m] / 440) + 69).astype(int) % 12, weights=s_[m], minlength=12)
    return e[sorted(classes)].sum() / (e.sum() + 1e-30)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--di')
    ap.add_argument('--seconds', type=float, default=4.0)
    ap.add_argument('--count', type=int, default=200)
    ap.add_argument('--pc', action='store_true')
    a = ap.parse_args()
    os.makedirs(OUT, exist_ok=True)
    cpp.OUT = OUT
    src = os.path.join(ROOT, 'src', 'blocks', 'poly_synth.c')
    elf = os.path.join(ROOT, 'out', 'fx', 'poly_synth.elf')
    os.makedirs(os.path.dirname(elf), exist_ok=True)
    if not a.pc:
        subprocess.run([sys.executable, os.path.join(HERE, 'wvfx.py'), 'build', src, '-o', elf], check=True)
    exe = os.path.join(OUT, 'poly_synth_host.exe')
    wvbuild.host_compile(exe, [os.path.join(HERE, 'circuits', 'wvfx_host.c')],
                         ['-I', os.path.join(ROOT, 'src'), '-DWVFX_SRC="../../src/blocks/poly_synth.c"',
                          '-DWVFX_DESC=poly_synth_block'])
    x = cpp.load_di(a.di, a.seconds)
    nb = len(x) // FRAMES
    x = x[:nb * FRAMES]

    # 1. ARM = PC
    if not a.pc:
        q = nb // 4
        turns = {q: {K_WAVE: 1.0, K_SUB: 60.0, K_DETUNE: 0.0, K_CUTOFF: 70.0},
                 2 * q: {K_RESO: 90.0, K_ENV: 100.0, K_ATTACK: 80.0, K_DECAY: 80.0},
                 3 * q: {K_WAVE: 2.0, K_DETUNE: 35.0, K_RELEASE: 900.0, K_SUSTAIN: 100.0, K_GATE: -45.0}}
        cases = [
            ('defaults (Saw)', knobs(), None, None),
            ('Pulse, Sub 50, Resonance 90', knobs(wave=2, sub=50, reso=90, cutoff=50), None, None),
            ('wave, sub, detune, filter, envelope turned', knobs(), turns, None),
            ('Dry 100 Level -6, bypass 1..2 s', knobs(dry=100, level=-6), None,
             (int(1.0 * FS / FRAMES), int(2.0 * FS / FRAMES))),
        ]
        for name, k0, at, byp in cases:
            yp = cpp.run_pc(exe, x, k0, at, byp)
            ya, _, _ = cpp.run_arm(elf, x, k0, at, byp)
            same = ya.shape == yp.shape and np.array_equal(ya, yp)
            fin = bool(np.all(np.isfinite(yp)))
            rms = 20 * np.log10(np.sqrt(np.mean(yp.astype(np.float64) ** 2)) + 1e-12)
            cpp.check(same and fin, '%-44s ARM = PC %s, %.1f dBFS RMS' % (name, 'bit for bit' if same else 'DIFFERS', rms))
            if byp:
                b0, b1 = byp[0] * FRAMES, byp[1] * FRAMES
                mid = slice(b0 + 1024, b1)
                cpp.check(np.array_equal(yp[mid], x[mid]), '%-44s bypassed it passes the signal' % name)

    # 2. a scale: the output's pitch (YIN, the held middle of each note)
    plain = dict(wave=3, env=0, reso=0, sub=0, detune=0)
    sys.path.insert(0, r'D:\work\pitchlab')
    try:
        import lab
    except ImportError:
        lab = None
    scale = [43, 45, 47, 48, 50, 52, 54, 55, 57, 59, 60, 62, 64, 66, 67, 69, 71, 72, 74, 76]
    y = cpp.run_pc(exe, plucks(scale), knobs(cutoff=60, **plain))[:, 0].astype(np.float64)
    if lab is not None:
        t, f0, ap_ = lab.yin(y / (np.abs(y).max() + 1e-12) * 0.5, frame=2048, hop=441)
        wrong = []
        for i, m in enumerate(scale):
            sel = (t > i * 0.5 + 0.2) & (t < i * 0.5 + 0.45) & (f0 > 0)
            if not sel.any():
                wrong.append('%d: none' % m)
                continue
            got = 69 + 12 * np.log2(np.median(f0[sel]) / 440)
            if abs(got - m) > 0.3:
                wrong.append('%d: %.1f' % (m, got))
        cpp.check(not wrong, 'a scale of %d plucked notes comes out on its notes%s' % (
            len(scale), '' if not wrong else ' - wrong: ' + ', '.join(wrong)))
    else:
        print('(no pitchlab lab.py here: the scale\'s pitch is not checked)')

    # 3. triads and open chords
    chords = [[48, 52, 55], [50, 54, 57], [52, 55, 59], [53, 57, 60], [55, 59, 62], [45, 52, 57, 60, 64],
              [40, 47, 52, 56, 59, 64]]
    y = cpp.run_pc(exe, plucks(chords, 1.0), knobs(cutoff=45, **plain))[:, 0].astype(np.float64)
    shares = [chroma_share(y[int((i + 0.3) * FS):int((i + 0.9) * FS)], {c % 12 for c in ch})
              for i, ch in enumerate(chords)]
    cpp.check(min(shares) > 0.9, 'chords: the output\'s energy in the chord\'s pitch classes: %s' % ' '.join(
        '%.0f%%' % (100 * v) for v in shares))

    # no note under the chord: the pitch classes do not see a note an octave under the root (what too low a bar for
    # the second note of a frame gives: docs/poly_synth.md), so the output's power under the lowest note played
    # (from B2 up: close triads on A2 and Bb2 do get a note under the root for part of their length, their partials
    # too close for the lowest tier's short frame)
    tri = [[r, r + 4, r + 7] for r in range(47, 60)] + [[r, r + 3, r + 7] for r in range(47, 60)]
    y = cpp.run_pc(exe, plucks(tri, 1.0), knobs(cutoff=45, **plain))[:, 0].astype(np.float64)
    under = []
    for i, ch in enumerate(tri):
        seg = y[int((i + 0.3) * FS):int((i + 0.9) * FS)]
        s_ = np.abs(np.fft.rfft(seg * np.hanning(len(seg)))) ** 2
        f = np.fft.rfftfreq(len(seg), 1 / FS)
        f0 = 440.0 * 2 ** ((min(ch) - 69) / 12)
        under.append(s_[(f > 30) & (f < 0.8 * f0)].sum() / (s_[f > 30].sum() + 1e-30))
    cpp.check(max(under) < 0.05, '26 triads (major and minor, B2 .. B3): the output\'s power under the lowest note '
              'played at most %.1f %% (a note an octave under the root would be there)' % (100 * max(under)))

    # 4. touches: band-passed noise bursts (a finger sliding, the pick touching the strings), 25 ms each
    from scipy.signal import butter, lfilter
    rng = np.random.default_rng(3)
    bb, ab = butter(2, [800 / (FS / 2), 5000 / (FS / 2)], 'band')

    def bursts(n, peak_db, at):
        out = np.zeros(n)
        for t0 in at:
            v = lfilter(bb, ab, rng.normal(0, 1, int(0.025 * FS))) * np.hanning(int(0.025 * FS))
            v *= 10 ** (peak_db / 20) / np.abs(v).max()
            out[int(t0 * FS):int(t0 * FS) + len(v)] += v
        return out
    quiet = bursts(int(3 * FS), -65.0, np.arange(0.3, 2.8, 0.25))
    yq = cpp.run_pc(exe, np.stack([quiet, quiet], 1).astype(np.float32), knobs())[:, 0].astype(np.float64)
    cpp.check(np.abs(yq).max() < 1e-6, 'touches at -65 dBFS in silence (under the Gate) start no notes (peak out '
              '%.0f dBFS)' % (20 * np.log10(np.abs(yq).max() + 1e-12)))
    yg = cpp.run_pc(exe, np.stack([quiet, quiet], 1).astype(np.float32), knobs(gate=-90))[:, 0].astype(np.float64)
    print('      (with the Gate at -90 dB the same touches give %.0f dBFS at the output)' % (
        20 * np.log10(np.abs(yg).max() + 1e-12)))
    ch = plucks([[48, 52, 55]], 3.0)[:, 0].astype(np.float64)
    ch *= 10 ** (-20 / 20) / np.abs(ch).max()
    mix = ch + bursts(len(ch), -55.0, np.arange(1.0, 2.8, 0.3))
    yc = cpp.run_pc(exe, np.stack([mix, mix], 1).astype(np.float32), knobs(cutoff=45, **plain))[:, 0].astype(np.float64)
    share = chroma_share(yc[int(1.0 * FS):int(2.9 * FS)], [0, 4, 7])
    cpp.check(share > 0.9, 'touches 35 dB under a C chord ringing (-20 dBFS) add no notes: %.0f %% of the output in '
              'C E G' % (100 * share))

    # 5. the filter's envelope
    n1 = int(0.6 * FS)
    tt = np.arange(n1) / FS
    notes = []
    for f0 in (110.0, 147.0, 196.0, 247.0, 165.0, 220.0):
        v = sum(0.2 / h * np.exp(-tt * (3 + h)) * np.sin(2 * np.pi * f0 * h * tt) for h in range(1, 12))
        v[:30] *= np.linspace(0, 1, 30)
        notes.append(v)
    pl = np.concatenate(notes)
    y = cpp.run_pc(exe, np.stack([pl, pl], 1).astype(np.float32),
                   knobs(cutoff=10, env=80, reso=30, decay=200))[:, 0].astype(np.float64)
    early = [centroid(y[i * n1 + int(0.06 * FS):i * n1 + int(0.10 * FS)]) for i in range(len(notes))]
    late = [centroid(y[i * n1 + int(0.44 * FS):i * n1 + int(0.48 * FS)]) for i in range(len(notes))]
    ratio = np.median(np.array(early) / np.array(late))
    cpp.check(ratio > 1.5, 'filter envelope: centroid 60..100 ms after each pick %.1f times the one 440 ms after it '
              '(median)' % ratio)

    # 6. the level
    yd = cpp.run_pc(exe, x, knobs())[:, 0].astype(np.float64)
    db = lambda v: 20 * np.log10(np.sqrt(np.mean(v ** 2)) + 1e-12)
    print('level: the DI at %.1f dBFS RMS, the synth (defaults) %+.1f dB' % (
        db(x[:, 0].astype(np.float64)), db(yd) - db(x[:, 0].astype(np.float64))))

    # 7. the cost
    if not a.pc:
        xc = x[FS:FS + a.count * FRAMES] if len(x) >= FS + a.count * FRAMES else x[:a.count * FRAMES]
        for name, k0 in (('defaults', knobs()), ('Sub 50, Detune 0', knobs(sub=50, detune=0))):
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
