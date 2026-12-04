"""waveod's modulators (docs/modulators.md) in the ARM emulator: a modulator moving a parameter while the audio runs.

    python tools/check_mods.py out/QME-200_waveod.bin [--elf build/fw/waveod.elf]

The whole firmware runs in tools/emu.py, reached over USB like waveod Studio. A preset without other blocks gets
Stereo Util with its Gain linked to MOD 1 (-24 dB at the modulator's 0, 0 dB at its 1); the output level per
block, against the same preset with the modulator off, must follow the modulator:

  LFO square 5 Hz           0 dB for 100 ms, -24 dB for 100 ms, ...
  LFO square, 1/4 synced    the same at 120 BPM: 250 ms each
  ENV, sens 0               the tone at -14 dBFS: 0.77 of the way, -5.6 dB
  SEQ 4 steps at 10 Hz      0 / 25 / 50 / 100 %: -24, -18, -12, 0 dB for 100 ms each

and the modulators come back from the pedal as stored (get).

  ADSR on footswitch A      A held 1.3 s while the tone plays (momentary trigger link): 100 ms up to 0 dB, 100 ms
                            down to -12 dB (sustain 50 %), there until A is let go, 200 ms back to -24 dB; held past
                            the long press (700 ms) and the preset stays (the global A long press is left alone)
"""
import argparse
import math
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import check_blocks as cb                                   # noqa: E402
from waveod_studio import controls, wvpreset                # noqa: E402

BLOCK_MS = 64 / 44.1
failures = 0


def check(cond, what):
    global failures
    print('%-5s %s' % ('ok' if cond else 'FAIL', what))
    failures += 0 if cond else 1


def preset_with(base, mod, extra=()):
    """`base` (no blocks) + Stereo Util in slot 0, its Gain on MOD 1 from -24 to 0 dB, MOD 1 = mod (or none);
    `extra` links added"""
    pr = wvpreset.Preset.decode(cb.with_blocks(base, [({}, True)]))
    link = controls.Link(controls.MOD1, controls.ALL, controls.PRESS, controls.PARAM, 0, cb.K_GAIN, controls.LINEAR,
                         0, -24.0, 0.0)
    pr.set_controls(controls.Table([link, *extra]))
    mods = pr.mods()
    if mod:
        mods[0] = dict(wvpreset.mod_default(mod['type']), **mod)
    pr.set_mods(mods)
    pr.name = 'MOD'
    return pr.encode()


def levels(left, blocks):
    """dB per block (RMS)"""
    out = []
    for b in range(blocks):
        xs = left[64 * b:64 * b + 64]
        e = math.sqrt(sum(x * x for x in xs) / 64)
        out.append(20 * math.log10(e) if e > 0 else -240.0)
    return out


ADSR = dict(type='adsr', attack=100, decay=100, sustain=50, hold=0, release=200, trig='hold', curve=[0, 0, 0])
ADSR_PRESS, ADSR_HELD = 100, 900                            # blocks: A goes down at block 100, up 900 blocks later


def adsr_value(t, t_on, t_off):
    """the ADSR above (0..1) t ms into the tone, A down at t_on, up at t_off"""
    if t < t_on:
        return 0.0
    if t < t_off:
        u = t - t_on
        return u / 100.0 if u < 100 else 1.0 - 0.5 * (u - 100) / 100.0 if u < 200 else 0.5
    u = t - t_off
    return 0.5 * (1.0 - u / 200.0) if u < 200 else 0.0


def adsr_run(w, p, index):
    """preset `index` with the tone, footswitch A held ADSR_HELD blocks from block ADSR_PRESS: left channel"""
    p.load(cb.EMPTY)
    p.load(index)
    b, mask = w.b, 1 << cb.emu.BUTTONS['A']
    base = ((w.phase + cb.WARM_BLOCKS) // 50 + 1) * 50
    for ph in range(w.phase, base):
        b.audio_block(ph, level=0.0)
        b.run_ms(1.4512)
    left = []
    for i in range(cb.TONE_BLOCKS):
        if i == ADSR_PRESS:
            b.buttons &= ~mask
        elif i == ADSR_PRESS + ADSR_HELD:
            b.buttons |= mask
        _, out = b.audio_block(base + i, freq=cb.FREQ, level=0.2)
        left += [v / 2 ** 31 for v in out[0::4]]
        b.run_ms(1.4512)
    w.phase = base + cb.TONE_BLOCKS
    if b.faults:
        sys.exit('FAULT: ' + '; '.join(b.faults))
    return left


def check_adsr(w, p, ref, index):
    rel = [g - r for g, r in zip(levels(adsr_run(w, p, index), cb.TONE_BLOCKS), ref)]
    # When the firmware sees the key (its input scan, the main loop) is not known to the block: the press and the
    # release are fitted (0.1 ms steps), then every block must sit on the curve; a block moving 0.35 dB or more
    # (the attack: 24 dB in 100 ms) is allowed half a block's movement (Stereo Util glides over a block)
    up = next(i for i, x in enumerate(rel) if x > -23.0)
    down = next(i for i, x in enumerate(rel) if i > up + 200 and x < -12.5)

    def worst(blocks, t_on, t_off):
        err = 0.0
        for i in blocks:
            t0, t1 = i * BLOCK_MS, (i + 1) * BLOCK_MS
            lo, hi = sorted((-24.0 + 24.0 * adsr_value(t0, t_on, t_off), -24.0 + 24.0 * adsr_value(t1, t_on, t_off)))
            slack = 0.1 + 0.5 * (hi - lo)
            err = max(err, lo - slack - rel[i], rel[i] - hi - slack)
        return err

    split = (up + down) // 2                                 # the press shapes the blocks before, the release after
    far = 1e9
    e_on, t_on = min((worst(range(split), up * BLOCK_MS + a * 0.1, far), up * BLOCK_MS + a * 0.1)
                     for a in range(-80, 1))
    e_off, t_off = min((worst(range(split, len(rel)), t_on, down * BLOCK_MS + d * 0.1), down * BLOCK_MS + d * 0.1)
                       for d in range(-80, 1))
    err = max(e_on, e_off, 0.0)
    held = (t_off - t_on) / BLOCK_MS
    sus = rel[int((t_on + 300) / BLOCK_MS):int((t_off - 20) / BLOCK_MS)]
    check(err < 0.15 and abs(held - ADSR_HELD) < 25,
          'ADSR on footswitch A: every block on the curve (worst %.2f dB past the band); A down at %.1f ms, held '
          '%.0f blocks (pressed %d), sustain %.2f..%.2f dB' % (err, t_on, held, ADSR_HELD, min(sus), max(sus)))
    check(p.info()['active'] == index, 'held past the long press: the preset stays (%d)' % p.info()['active'])


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('fw')
    ap.add_argument('--elf', default=os.path.join(cb.emu.ROOT, 'build', 'fw', 'waveod.elf'))
    a = ap.parse_args()
    cb.TONE_BLOCKS = 600                                     # 870 ms
    w = cb.ce.Waveod(a.fw, a.elf)
    p = cb.Pedal(transport=cb.Transport(w), timeout=60)
    play = cb.Player(w)
    _, data = p.get(0)
    base = cb.empty(data)
    p.put(cb.EMPTY, base)

    cases = [
        ('LFO square 5 Hz', dict(type='lfo', shape='square', rate=5.0),
         lambda t: 0.0 if (t % 200) < 100 else -24.0),
        ('LFO square 1/4 synced', dict(type='lfo', shape='square', sync=5),
         lambda t: 0.0 if (t % 500) < 250 else -24.0),
        ('ENV sens 0', dict(type='env', sens=0, attack=10, release=200), None),
        ('SEQ 4 steps 10 Hz', dict(type='seq', steps=4, rate=10.0, step=[0, 25, 50, 100] + [0] * 12),
         lambda t: (-24.0, -18.0, -12.0, 0.0)[int(t // 100) % 4]),
    ]
    p.put(21, preset_with(base, None))
    for i, (_, mod, _) in enumerate(cases):
        p.put(22 + i, preset_with(base, mod))

    ref_l, _, ref_cost = play.run(p, 21, count=True)
    ref = levels(ref_l, cb.TONE_BLOCKS)
    # blocks 25 apart see the tone (200 samples a period) at the same place
    check(abs(ref[599] - ref[299]) < 0.01, 'modulator off: steady, %.2f dB per block' % ref[599])
    tone_db = 20 * math.log10(0.2)
    for i, (name, mod, want) in enumerate(cases):
        l, _, cost = play.run(p, 22 + i, count=True)
        got = levels(l, cb.TONE_BLOCKS)
        rel = [g - r for g, r in zip(got, ref)]
        if want is None:                                     # ENV: a steady tone, a steady value
            v = (tone_db + 60.0) / 60.0
            expect = -24.0 + 24.0 * v
            settled = rel[200:]
            err = max(abs(x - expect) for x in settled)
            check(err < 0.3, '%-22s %.2f dB (want %.2f, the tone at %.1f dBFS), off by %.2f dB; %d instructions (%+d)'
                  % (name, sum(settled) / len(settled), expect, tone_db, err, cost, cost - ref_cost))
            continue
        # The modulator's clock starts at the load, before the warm-up, so where it is when the tone starts is not
        # known: every offset is tried and the best kept. The block a value changes in, and the one after (Stereo
        # Util moves over a block), are left out.
        best = None
        for off in range(0, 1000):
            wrong = counted = 0
            for b, x in enumerate(rel):
                t0, t1 = b * BLOCK_MS + off, (b + 1) * BLOCK_MS + off
                if want(t0) != want(t1 - 0.01) or want(t0 - BLOCK_MS) != want(t0):
                    continue
                counted += 1
                wrong += abs(x - want(t0)) > 0.1
            if best is None or wrong < best[0]:
                best = (wrong, counted, off)
        check(best[0] == 0, '%-22s %d blocks away from a change all at the expected level (%d wrong; offset %d ms); '
              '%d instructions (%+d)' % (name, best[1], best[0], best[2], cost, cost - ref_cost))

    adsr_at = 22 + len(cases)
    trigger = controls.Link(controls.A, controls.ALL, controls.MOMENT, controls.MOD_TRIG, -1, 0)
    p.put(adsr_at, preset_with(base, ADSR, [trigger]))
    cb.TONE_BLOCKS = ADSR_PRESS + ADSR_HELD + 250            # 200 ms of release and some rest after
    ref_l, _, _ = play.run(p, 21)
    check_adsr(w, p, levels(ref_l, cb.TONE_BLOCKS), adsr_at)

    _, back = p.get(22 + 3)
    m = wvpreset.Preset.decode(back).mods()[0]
    check(m['type'] == 'seq' and m['steps'] == 4 and m['step'][:4] == [0, 25, 50, 100] and m['rate'] == 10.0,
          'the pedal keeps the modulators: %s' % {k: m[k] for k in ('type', 'steps', 'rate')})
    print('%d failed' % failures)
    return 1 if failures else 0


if __name__ == '__main__':
    sys.exit(main())
