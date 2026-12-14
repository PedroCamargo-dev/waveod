"""waveod's tone capture math (src/dsp/) against numpy.

    python tools/check_tonecap.py --psd [--seconds 2]

--psd: the Welch PSD of src/dsp/psd.h (2048-sample Hann windows, 50% overlap, the mean of |X|^2 per bin) of a
synthetic guitar-like signal: the C side runs in the unit tests' host program, `waveod-tests --psd-apply IN OUT`
(tools/wvbuild.py), and numpy computes the same windows with numpy.fft.rfft. Every bin must agree to 1e-3
relative (and 1e-6 of the peak, for the bins at the noise floor); the peak is reported in Hz. Prints `PSD ok`.
"""
import argparse
import os
import subprocess
import sys
import tempfile

import numpy as np

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import wvbuild

RATE = 44100
N = 2048
HOP = N // 2
BINS = N // 2 + 1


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


def run_native(x):
    d = tempfile.mkdtemp()
    inp, out = os.path.join(d, 'in.bin'), os.path.join(d, 'out.bin')
    np.ascontiguousarray(x, np.float32).tofile(inp)
    wvbuild.tests(['--psd-apply', inp, out], check=True, stdout=subprocess.DEVNULL)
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


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--psd', action='store_true', help='the Welch PSD against numpy.fft.rfft')
    ap.add_argument('--seconds', type=float, default=2.0, help='the synthetic signal (default 2)')
    a = ap.parse_args()
    if a.psd:
        return check_psd(a)
    ap.print_help()
    return 1


if __name__ == '__main__':
    sys.exit(main())
