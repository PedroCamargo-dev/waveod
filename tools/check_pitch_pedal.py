"""The Pitch Pedal (src/blocks/pitch_pedal.c, docs/pitch_pedal.md) as an ARM module against its PC build.

    python tools/check_pitch_pedal.py [--di FILE.wav|.f32] [--seconds 4] [--count 400]

1. The block is built as a module (tools/wvfx.py build) and for the PC (tools/circuits/wvfx_host.c). At each
   setting both run the same signal block by block, with the same knob changes (a pedal sweep, bypass on and
   off). Pass: the module's output is the PC build's bit for bit, and finite.
2. The pitch on the PC build: a tone of 220 Hz at each interval comes out within 3 cents of 220 x 2^(st / 12)
   (the strongest FFT peak of the last second, interpolated).
3. The cost: instructions per block in Unicorn over --count blocks of the guitar at +12 and +24 (median, the
   largest) and an M7 cycle estimate (tools/wvfx_emu.py's instruction classes).

The input is the guitar DI (--di; out/circuits/di.f32 when there is one; else a decaying 110 Hz pluck).
"""
import argparse
import os
import subprocess
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
OUT = os.path.join(ROOT, 'out', 'pitch_pedal')
FS = 44100
FRAMES = 64
sys.path.insert(0, HERE)
import wvbuild                                                      # noqa: E402
import wvfx_emu                                                     # noqa: E402

K_PEDAL, K_TOE, K_HEEL, K_RISE, K_FALL, K_MIX, K_LEVEL = range(7)
DEFAULTS = [0.0, 12.0, 0.0, 0.0, 0.0, 100.0, 0.0]
FAILED = []


def check(ok, text):
    print(('ok    ' if ok else 'FAIL  ') + text, flush=True)
    if not ok:
        FAILED.append(text)


def knobs(**kw):
    k = DEFAULTS + [0.0] * (15 - len(DEFAULTS))
    names = {'pedal': K_PEDAL, 'toe': K_TOE, 'heel': K_HEEL, 'rise': K_RISE, 'fall': K_FALL, 'mix': K_MIX,
             'level': K_LEVEL}
    for n, v in kw.items():
        k[names[n]] = float(v)
    return k


def load_di(path, seconds):
    if path and path.lower().endswith('.wav'):
        from scipy.io import wavfile
        rate, x = wavfile.read(path)
        x = x.astype(np.float64)
        if x.ndim > 1:
            x = x.mean(1)
        x /= {np.dtype('int16'): 32768.0, np.dtype('int32'): 2147483648.0}.get(np.dtype(wavfile.read(path)[1].dtype),
                                                                                 1.0)
        if rate != FS:
            from scipy.signal import resample_poly
            x = resample_poly(x, FS, rate)
        x = x[:int(seconds * FS)]
        return np.stack([x, x], 1).astype(np.float32)
    path = path or os.path.join(ROOT, 'out', 'circuits', 'di.f32')
    if os.path.exists(path):
        x = np.fromfile(path, np.float32).reshape(-1, 2)
        return x[int(3.5 * FS):int((3.5 + seconds) * FS)].copy()
    t = np.arange(int(seconds * FS)) / FS
    l = sum(0.3 / h * np.exp(-t * (1 + h)) * np.sin(2 * np.pi * 110.0 * h * t) for h in range(1, 12))
    return np.stack([l, l], 1).astype(np.float32)


def run_pc(exe, x, k0, at=None, bypass=None):
    fi, fo = os.path.join(OUT, 'in.f32'), os.path.join(OUT, 'pc.f32')
    x.astype(np.float32).tofile(fi)
    env = dict(os.environ, WVFX_WORDS=','.join('%.9g' % v for v in k0))
    if at:
        env['WVFX_KNOBS_AT'] = ';'.join('%d:%s' % (b, ','.join('%d=%.9g' % kv for kv in kv_.items()))
                                        for b, kv_ in sorted(at.items()))
    if bypass:
        env['WVFX_BYPASS'] = '%d-%d' % bypass
    subprocess.run([exe, fi, fo], check=True, env=env)
    return np.fromfile(fo, np.float32).reshape(-1, 2)


def run_arm(elf, x, k0, at=None, bypass=None, count=0, profile=False):
    r = wvfx_emu.Runner(elf)
    if profile:
        r.profile = {}
    k = list(k0)
    if r.start(k):
        sys.exit('init failed')
    flat = x.astype(np.float32).reshape(-1)
    out, costs = [], []
    for b in range(len(flat) // (2 * FRAMES)):
        for i, v in (at or {}).get(b, {}).items():
            k[i] = v
        en = not (bypass and bypass[0] <= b < bypass[1])
        y, c, _ = r.block(list(flat[2 * FRAMES * b:2 * FRAMES * (b + 1)]), k, enabled=en, count=b < count)
        out += y
        if b < count:
            costs.append(c)
    return np.array(out, np.float32).reshape(-1, 2), costs, r


def peak_hz(y):
    y = y[-FS:]
    w = np.hanning(len(y))
    s = np.abs(np.fft.rfft(y * w, 8 * len(y)))
    i = int(np.argmax(s[1:])) + 1
    a, b, c = np.log(s[i - 1] + 1e-30), np.log(s[i] + 1e-30), np.log(s[i + 1] + 1e-30)
    d = 0.5 * (a - c) / (a - 2 * b + c)
    return (i + d) * FS / (8 * len(y))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--di')
    ap.add_argument('--seconds', type=float, default=4.0)
    ap.add_argument('--count', type=int, default=400)
    a = ap.parse_args()
    os.makedirs(OUT, exist_ok=True)
    src = os.path.join(ROOT, 'src', 'blocks', 'pitch_pedal.c')
    elf = os.path.join(ROOT, 'out', 'fx', 'pitch_pedal.elf')
    os.makedirs(os.path.dirname(elf), exist_ok=True)
    subprocess.run([sys.executable, os.path.join(HERE, 'wvfx.py'), 'build', src, '-o', elf], check=True)
    exe = os.path.join(OUT, 'pitch_pedal_host.exe')
    wvbuild.host_compile(exe, [os.path.join(HERE, 'circuits', 'wvfx_host.c')],
                         ['-I', os.path.join(ROOT, 'src'), '-DWVFX_SRC="../../src/blocks/pitch_pedal.c"',
                          '-DWVFX_DESC=pitch_pedal_block'])
    x = load_di(a.di, a.seconds)
    nb = len(x) // FRAMES
    x = x[:nb * FRAMES]

    # 1. ARM = PC
    sweep = {}
    for b in range(nb):                                 # the pedal: heel 0.5 s, up in 0.3 s, toe 0.7 s, down
        t = (b * FRAMES / FS) % 2.0
        # float32 values: the PC build gets the knobs as text, the module as float32; a float64 value could round
        # to two different float32s
        sweep[b] = {K_PEDAL: float(np.float32(np.interp(t, [0, 0.5, 0.8, 1.5, 1.8, 2.0], [0, 0, 100, 100, 0, 0])))}
    cases = [
        ('Toe +12, pedal down', knobs(pedal=100), None, None),
        ('Toe -12, pedal down', knobs(pedal=100, toe=-12), None, None),
        ('Toe +24, pedal down', knobs(pedal=100, toe=24), None, None),
        ('Toe -24, pedal down', knobs(pedal=100, toe=-24), None, None),
        ('Heel -5 Toe +7, sweep', knobs(heel=-5, toe=7), sweep, None),
        ('Toe +12, sweep, Rise 300 Fall 600', knobs(rise=300, fall=600), sweep, None),
        ('Toe +12 Mix 50 Level -6, bypass 1..2 s', knobs(pedal=100, mix=50, level=-6), None,
         (int(1.0 * FS / FRAMES), int(2.0 * FS / FRAMES))),
    ]
    for name, k0, at, byp in cases:
        yp = run_pc(exe, x, k0, at, byp)
        ya, _, _ = run_arm(elf, x, k0, at, byp)
        same = ya.shape == yp.shape and np.array_equal(ya, yp)
        fin = bool(np.all(np.isfinite(yp)))
        rms = 20 * np.log10(np.sqrt(np.mean(yp.astype(np.float64) ** 2)) + 1e-12)
        check(same and fin, '%-40s ARM = PC %s, %.1f dBFS RMS' % (name, 'bit for bit' if same else 'DIFFERS', rms))
        if byp:
            b0, b1 = byp[0] * FRAMES, byp[1] * FRAMES
            mid = slice(b0 + 1024, b1)                  # past the fade
            check(np.array_equal(yp[mid], x[mid]), '%-40s bypassed it passes the signal' % name)

    # 2. the pitch
    t = np.arange(3 * FS) / FS
    tone = sum(0.2 / h * np.sin(2 * np.pi * 220.0 * h * t) for h in range(1, 6))
    tone = np.stack([tone, tone], 1).astype(np.float32)
    for st in (-24, -12, -5, 7, 12, 19, 24):
        y = run_pc(exe, tone, knobs(pedal=100, toe=st))[:, 0].astype(np.float64)
        f = peak_hz(y)
        want = 220.0 * 2 ** (st / 12)
        c = 1200 * np.log2(f / want)
        check(abs(c) < 3.0, 'pitch %+3d st: %.2f Hz (want %.2f, %+.2f cents)' % (st, f, want, c))

    # 3. the cost
    for st in (12, 24, -12):
        _, costs, r = run_arm(elf, x[:a.count * FRAMES], knobs(pedal=100, toe=st), count=a.count, profile=True)
        cs = sorted(costs)
        cyc = estimate(r, len(costs))
        print('cost  %+3d st: median %d, largest %d instructions per block; ~%.0f M7 cycles per block on average '
              '(%.1f %% of a block at 600 MHz)' % (st, cs[len(cs) // 2], cs[-1], cyc, 100 * cyc / (600e6 * FRAMES / FS)))
    if FAILED:
        sys.exit('%d failed' % len(FAILED))
    print('all passed')


def estimate(r, blocks):
    """M7 cycles per block from the instruction profile (wvfx_emu.CLASSES), averaged over the blocks"""
    from capstone import Cs, CS_ARCH_ARM, CS_MODE_THUMB, CS_MODE_MCLASS
    md = Cs(CS_ARCH_ARM, CS_MODE_THUMB | CS_MODE_MCLASS)
    total = 0.0
    for addr, n in r.profile.items():
        code = bytes(r.uc.mem_read(addr, 4))
        ins = next(md.disasm(code, addr, 1), None)
        cost = 1.0
        if ins is not None:
            base = wvfx_emu.classify_name(ins.mnemonic)
            for _, names, c in wvfx_emu.CLASSES:
                if base in names:
                    cost = c
                    break
        total += n * cost
    return total / max(1, blocks)


if __name__ == '__main__':
    main()
