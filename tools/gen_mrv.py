"""The multi-resolution vocoder's tables (src/blocks/shifter/mrv_tab.h) for FX > Poly Shift (docs/poly_shift.md).

    python tools/gen_mrv.py

- The half-band filter of the pyramid: two paths of first-order all-passes in z^2 (an elliptic half-band, the
  design of the HIIR library's PolyphaseIir2Designer), the same for every stage, down and up; and its phase by
  frequency (a partial handed from one tier to the next goes on in step: mrv.h mv_chain).
- The roots of unity of the FFTs (512 of them) and the order the forward FFT leaves its bins in.
- The window pairs. Analysis: a sine rise over N - M samples, then a fall of cosine^0.7 over the last M (on the
  bench's chords half a dB cleaner than a Hann rise and a cosine fall: the flatter rise weighs the past more).
  Synthesis: only the last 2M samples, such that analysis x synthesis = Hann(2M) there; with the hop M / 2 the
  frames add up to a constant. The synthesis tables carry the scale of the inverse FFT and of the overlap, and come at the tier's
  rate and at twice it (an inverse FFT of twice the size).
- Under MV_MUL4: the same at four times the rate (an inverse FFT of 1024 points: its order and the roots of 1024).
"""
import math
import os

import numpy as np
from scipy.signal import freqz

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(os.path.dirname(HERE), 'src', 'blocks', 'shifter', 'mrv_tab.h')

N = 256                                         # every tier's frame
FALLS = [16, 24, 32, 48, 64]                    # the M a tier may use
HB_COEFS, HB_TBW = 4, 0.1                       # the half-band: coefficients, transition (of the high rate)
RISE, FALL = 1.0, 0.7                           # the analysis window: sine^RISE up, cosine^FALL down


# ---------------------------------------------------------------- half-band (after HIIR, L. de Soras)

def _acc_num(q, order, c):
    acc, i, j = 0.0, 0, 1
    while True:
        t = q ** (i * (i + 1)) * math.sin((2 * i + 1) * c * math.pi / order) * j
        acc += t
        j, i = -j, i + 1
        if abs(t) < 1e-100:
            return acc


def _acc_den(q, order, c):
    acc, i, j = 0.0, 1, -1
    while True:
        t = q ** (i * i) * math.cos(2 * i * c * math.pi / order) * j
        acc += t
        j, i = -j, i + 1
        if abs(t) < 1e-100:
            return acc


def halfband(n, tbw):
    k = math.tan((1 - 2 * tbw) * math.pi / 4) ** 2
    kk = (1 - k * k) ** 0.25
    e = 0.5 * (1 - kk) / (1 + kk)
    e4 = e ** 4
    q = e * (1 + e4 * (2 + e4 * (15 + 150 * e4)))
    order = 2 * n + 1
    out = []
    for i in range(n):
        c = i + 1
        ww = (_acc_num(q, order, c) * q ** 0.25 / (_acc_den(q, order, c) + 0.5)) ** 2
        x = math.sqrt((1 - ww * k) * (1 - ww / k)) / (1 + ww)
        out.append((1 - x) / (1 + x))
    return out


def halfband_response(coefs, w):
    """H(z) = (A0(z^2) + z^-1 A1(z^2)) / 2, A0 the even coefficients, A1 the odd ones"""
    z2 = np.exp(-2j * w)
    paths = [np.ones(len(w), complex), np.ones(len(w), complex)]
    for i, a in enumerate(coefs):
        paths[i % 2] *= (a + z2) / (1 + a * z2)
    return 0.5 * (paths[0] + np.exp(-1j * w) * paths[1])


# ---------------------------------------------------------------- FFT order

def dif_order(n):
    """where the forward FFT (mrv.h mv_fft: radix 2 first when log2 n is odd, then radix 4) leaves bin k"""
    pos = np.zeros(n, int)
    for k in range(n):
        x = np.exp(2j * np.pi * k * np.arange(n) / n)
        L = n
        if int(math.log2(n)) % 2:
            h = L // 2
            for b in range(0, n, L):
                u, v = x[b:b + h].copy(), x[b + h:b + L].copy()
                x[b:b + h] = u + v
                x[b + h:b + L] = (u - v) * np.exp(-2j * np.pi * np.arange(h) / L)
            L = h
        while L >= 4:
            qq = L // 4
            w = np.exp(-2j * np.pi * np.arange(qq) / L)
            for b in range(0, n, L):
                a, bb, c, d = (x[b + i * qq:b + (i + 1) * qq].copy() for i in range(4))
                t0, t1, t2, t3 = a + c, a - c, bb + d, bb - d
                x[b:b + qq] = t0 + t2
                x[b + qq:b + 2 * qq] = (t0 - t2) * w ** 2
                x[b + 2 * qq:b + 3 * qq] = (t1 - 1j * t3) * w
                x[b + 3 * qq:b + 4 * qq] = (t1 + 1j * t3) * w ** 3
            L = qq
        p = int(np.argmax(np.abs(x)))
        assert abs(abs(x[p]) - n) < 1e-6 * n and np.sum(np.abs(x)) < n * (1 + 1e-6)
        pos[k] = p
    return pos


# ---------------------------------------------------------------- windows

def wa_at(t, M):
    """the analysis window at time t (samples from the frame's start; a sample n sits at n + 0.5)"""
    t = np.asarray(t, float)
    up = np.sin(0.5 * np.pi * t / (N - M)) ** RISE
    fall = np.maximum(np.cos(0.5 * np.pi * (t - (N - M)) / M), 0.0) ** FALL
    return np.where(t < N - M, up, fall)


def windows(M):
    wa = wa_at(np.arange(N) + 0.5, M)
    out = [wa]
    for mul in (1, 2, 4):                           # the synthesis window at the tier's rate, twice and four times it
        t = N - 2 * M + np.arange(2 * M * mul) / mul + 0.5
        h = np.sin(np.pi * (t - (N - 2 * M)) / (2 * M)) ** 2
        w = wa_at(t, M)                             # (at four times the rate the last sample lies past the frame's
        ok = w > 0                                  # end, where the window is 0: nothing of it is used)
        out.append(np.where(ok, h / np.where(ok, w, 1.0), 0.0) / N)    # 2 / N: the inverse FFT; 1 / 2: Hann(2M) at the hop M / 2
    return out


def _f(x):
    t = '%.9g' % x
    return t + ('f' if '.' in t or 'e' in t else '.0f')


def carr(name, v, per=8, fmt=None):
    s = f'static const {name}[{len(v)}] = {{\n'
    for i in range(0, len(v), per):
        s += '    ' + ', '.join(fmt % x if fmt else _f(x) for x in v[i:i + per]) + ',\n'
    return s + '};\n'


def main():
    hb = halfband(HB_COEFS, HB_TBW)
    w = np.linspace(0, np.pi, 4097)
    H = np.abs(halfband_response(hb, w))
    f = w / (2 * np.pi)
    stop = 20 * np.log10(H[f >= 0.25 + HB_TBW / 2].max())
    ripple = 20 * np.log10(H[f <= 0.25 - HB_TBW / 2].min())
    print(f'half-band: {HB_COEFS} coefficients, stopband {stop:.1f} dB, passband down to {ripple:.4f} dB')
    assert stop < -60
    s = '/* Generated by tools/gen_mrv.py: the multi-resolution vocoder\'s tables (shifter/mrv.h). */\n#pragma once\n\n'
    s += f'#define MV_N {N}\n#define MV_HB {HB_COEFS}\n\n'
    s += '/* the half-band\'s all-pass coefficients: the even ones one path, the odd ones the other */\n'
    s += carr('float MV_HBC', hb, 4)
    # the half-band's phase by frequency, i / 512 of its high rate: the mean of its two paths' (they are in step in
    # the pass band), a section (a + z^-2) / (1 + a z^-2) turning by -2 atan((1 - a) / (1 + a) tan w)
    wq = 2 * np.pi * np.arange(129) / 512
    a0, a1 = np.zeros(129), -wq.copy()
    for i, a in enumerate(hb):
        ap = -2 * np.arctan((1 - a) / (1 + a) * np.tan(wq))
        if i & 1:
            a1 += ap
        else:
            a0 += ap
    s += '\n/* the half-band\'s phase at i / 512 of its high rate, in turns (the pass band and a little more) */\n'
    s += carr('float MV_HBP', 0.5 * (a0 + a1) / (2 * np.pi), 8)
    s += '\n/* e^(-j 2 pi k / 512): cos, -sin */\n'
    k = np.arange(512)
    tw = np.stack([np.cos(2 * np.pi * k / 512), -np.sin(2 * np.pi * k / 512)], 1).ravel()
    s += carr('float MV_TW', tw, 8)
    for n in (128, 256):
        s += f'\n/* where the forward FFT of {n} points leaves bin k */\n'
        s += carr(f'unsigned char MV_ORD{n}', dif_order(n), 16, '%d')
    s += '\n/* window pairs by fall M: the analysis window, the synthesis one (2M), the same at twice the rate (4M) */\n'
    for M in FALLS:
        wa, ws1, ws2, _ = windows(M)
        s += carr(f'float MV_WA{M}', wa)
        s += carr(f'float MV_WS{M}', ws1)
        s += carr(f'float MV_WS{M}X', ws2)
    # a tier at four times its rate (MV_MUL4: Poly Organ's highest drawbars)
    s += '\n#ifdef MV_MUL4\n/* e^(-j 2 pi k / 1024), k = 0 .. 256: cos, -sin */\n'
    k = np.arange(257)
    s += carr('float MV_TW4', np.stack([np.cos(2 * np.pi * k / 1024), -np.sin(2 * np.pi * k / 1024)], 1).ravel(), 8)
    s += '\n/* where the forward FFT of 512 points leaves bin k */\n'
    s += carr('unsigned short MV_ORD512', dif_order(512), 16, '%d')
    s += '\n/* the synthesis windows at four times the rate (8M) */\n'
    for M in FALLS:
        s += carr(f'float MV_WS{M}Q', windows(M)[3])
    s += '#endif\n'
    with open(OUT, 'w', newline='\n') as fh:
        fh.write(s)
    print('wrote', OUT, f'({len(s) // 1024} KB of text)')


if __name__ == '__main__':
    main()
