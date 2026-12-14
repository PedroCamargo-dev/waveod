"""waveod's tone capture math (src/dsp/) against numpy.

    python tools/check_tonecap.py --psd [--seconds 2]
    python tools/check_tonecap.py --minphase

--psd: the Welch PSD of src/dsp/psd.h (2048-sample Hann windows, 50% overlap, the mean of |X|^2 per bin) of a
synthetic guitar-like signal: the C side runs in the unit tests' host program, `waveod-tests --psd-apply IN OUT`
(tools/wvbuild.py), and numpy computes the same windows with numpy.fft.rfft. Every bin must agree to 1e-3
relative (and 1e-6 of the peak, for the bins at the noise floor); the peak is reported in Hz. Prints `PSD ok`.

--minphase: the minimum-phase FIR of src/dsp/minphase.h from a magnitude curve, `waveod-tests --minphase-apply
MAG TAPS`, against scipy.signal.minimum_phase(method='homomorphic', n_fft=2048) of the zero-phase FIR that
`np.fft.irfft(mag, 2048)` is (the same curve, the same chain: real cepstrum, fold, e^it, inverse). The C's
truncation to 512 taps, its half-Hann fade on the last 64 and its peak at 0.99 are applied to the reference
before comparing: the taps to 1e-3, the response at the 1025 bins to 0.1 dB, the phase to 1 deg. Two curves: a
plausible amp's (a low-mid hump, a presence peak, a top-end rolloff) and a +6 dB shelf above 2 kHz. Prints
`minphase ok`.
"""
import argparse
import os
import subprocess
import sys
import tempfile
import warnings

import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import wvbuild

RATE = 44100
N = 2048
HOP = N // 2
BINS = N // 2 + 1
TAPS = 512
FADE = 64


def signal(seconds):
    """three tones and a little noise, float32 as the pedal's samples are"""
    n = int(round(seconds * RATE))
    t = np.arange(n) / RATE
    x = (0.5 * np.sin(2 * np.pi * 110.0 * t) + 0.3 * np.sin(2 * np.pi * 441.0 * t + 0.3) +
         0.1 * np.sin(2 * np.pi * 2500.0 * t))
    x += 1e-3 * np.random.default_rng(7).uniform(-1.0, 1.0, n)
    return x.astype(np.float32)


def windows(x):
    """the complete windows (the C drops the samples that do not fill one) and the samples they cover"""
    n = 1 + (len(x) - N) // HOP if len(x) >= N else 0
    return n, N + HOP * (n - 1) if n else 0


def psd(x):
    """the mean of |X|^2 per bin: the same Hann (0.5 - 0.5 cos(2 pi i / N)) and 50% overlap as dsp/psd.c"""
    n, used = windows(x)
    w = 0.5 - 0.5 * np.cos(2 * np.pi * np.arange(N) / N)
    x = x[:used].astype(np.float64)
    acc = np.zeros(BINS)
    for j in range(n):
        acc += np.abs(np.fft.rfft(x[j * HOP:j * HOP + N] * w)) ** 2
    return acc / n if n else acc


def run_native(x, mode='--psd-apply'):
    d = tempfile.mkdtemp()
    inp, out = os.path.join(d, 'in.bin'), os.path.join(d, 'out.bin')
    np.ascontiguousarray(x, np.float32).tofile(inp)
    wvbuild.tests([mode, inp, out], check=True, stdout=subprocess.DEVNULL)
    return np.fromfile(out, np.float32)


def check_psd(a):
    x = signal(a.seconds)
    got, ref = run_native(x), psd(x)
    if got.shape != ref.shape:
        print('PSD: %d bins from the C, %d from numpy' % (got.shape[0], ref.shape[0]))
        return 1
    err = np.abs(got.astype(np.float64) - ref)
    peak = float(ref.max())
    bad = err > 1e-3 * ref + 1e-6 * peak
    n, used = windows(x)
    hz = float(np.argmax(got[1:]) + 1) * RATE / N
    print('PSD: %d windows (%d samples), peak %.1f Hz, largest error %.2e of the peak' %
          (n, used, hz, float(err.max()) / peak if peak else 0.0))
    if bad.any():
        print('PSD: %d bins out of tolerance, worst %.2e relative' %
              (int(bad.sum()), float((err / np.maximum(ref, 1e-30)).max())))
        return 1
    print('PSD ok')
    return 0


def curve():
    """a plausible amp's curve: a low-mid hump, a presence peak and a top-end rolloff (linear magnitudes)"""
    f = np.maximum(np.arange(BINS) * (RATE / N), 1.0)
    db = (5.0 * np.exp(-0.5 * (np.log2(f / 120.0) / 0.8) ** 2) +
          4.0 * np.exp(-0.5 * (np.log2(f / 2500.0) / 0.6) ** 2) -
          8.0 * np.clip(np.log2(f / 8000.0), 0.0, 1.0))
    return 10 ** (db / 20)


def shelf(db=6.0, hz=2000.0, octaves=0.5):
    """+`db` above `hz`, the transition over `octaves` octaves (linear magnitudes)"""
    f = np.arange(BINS) * (RATE / N)
    t = np.clip((np.log2(np.maximum(f, 1e-9) / hz) + octaves / 2) / octaves, 0.0, 1.0)
    return 10 ** (db * t / 20)


def ref_taps(mag):
    """scipy's minimum phase of the zero-phase FIR that `mag` describes: the C chain's reference"""
    from scipy import signal

    h = np.fft.irfft(np.asarray(mag, np.float64), n=N)
    with warnings.catch_warnings():
        # h is symmetric around the circle (h[n] == h[N - n]); scipy's check looks for plain symmetry and warns
        warnings.simplefilter('ignore', RuntimeWarning)
        return signal.minimum_phase(h, method='homomorphic', n_fft=N, half=False)


def post(taps):
    """what minphase_fir does to the first TAPS samples: the half-Hann fade at the end, the peak at 0.99; and the
    dB of overall gain that puts the peak there (the response's shape is kept, its level is the caller's)"""
    t = np.array(taps[:TAPS], np.float64)
    t[TAPS - FADE:] *= 0.5 + 0.5 * np.cos(np.pi * np.arange(FADE) / FADE)
    peak = float(np.abs(t).max())
    return t * (0.99 / peak), 20 * np.log10(0.99 / peak)


def response(taps):
    """the FIR's response at the BINS bins of the N-point spectrum"""
    w = np.arange(BINS) * (2 * np.pi / N)
    return np.exp(-1j * np.outer(w, np.arange(len(taps)))) @ taps


def phase_of(mag):
    """the phase a minimum-phase filter with this magnitude must have: minus the Hilbert transform of the log
    magnitude (the defining relation), computed here independently of scipy's cepstrum route"""
    from scipy import signal

    l = np.log(np.maximum(np.asarray(mag, np.float64), 1e-6))
    return -np.imag(signal.hilbert(np.r_[l, l[1:-1][::-1]]))[:BINS]


def check_minphase(a):
    bad = 0
    for name, mag in (('curve', curve()), ('shelf +6 dB above 2 kHz', shelf())):
        got = run_native(mag, '--minphase-apply')
        ref, gain = post(ref_taps(mag))
        if got.shape != ref.shape:
            print('minphase: %d taps from the C, %d from scipy' % (got.shape[0], ref.shape[0]))
            return 1
        dt = float(np.abs(got - ref).max())
        hg, hr = response(got), response(ref)
        dm = float(np.abs(20 * np.log10(np.abs(hg)) - 20 * np.log10(np.abs(hr))).max())
        dp = float(np.abs(np.angle(hg * np.conj(hr), deg=True)).max())
        # the phase of the 512 taps (truncation and fade included) against the minimum-phase relation itself
        dh = float(np.abs(np.angle(hg * np.exp(-1j * phase_of(mag)), deg=True)).max())
        print('minphase %s: time %.1e (1e-3), magnitude %.2e dB (0.1), phase %.3f deg (1), '
              'vs the Hilbert relation %.3f deg (2), peak %+.2f dB' % (name, dt, dm, dp, dh, gain))
        bad += dt > 1e-3 or dm > 0.1 or dp > 1.0 or dh > 2.0
    if bad:
        print('minphase: %d curve(s) out of tolerance' % bad)
        return 1
    print('minphase ok')
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--psd', action='store_true', help='the Welch PSD against numpy.fft.rfft')
    ap.add_argument('--minphase', action='store_true',
                    help='the minimum-phase FIR against scipy.signal.minimum_phase')
    ap.add_argument('--seconds', type=float, default=2.0, help='the synthetic signal (default 2)')
    a = ap.parse_args()
    if a.psd:
        return check_psd(a)
    if a.minphase:
        return check_minphase(a)
    ap.print_help()
    return 1


if __name__ == '__main__':
    sys.exit(main())
