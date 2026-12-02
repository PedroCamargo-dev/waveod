"""Re-amping without a pedal (waveod_studio/reamp.py): the file sent in pieces, the loop the callback plays (its
wrap, the fades at its ends, the gain, the clip, the channel), the loop's part, the file kept between runs.
python tests/test_reamp.py"""
import array
import base64
import math
import os
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from waveod_studio import reamp as RP        # noqa: E402

failed = 0


def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what))
    failed += not cond


def load(p, x, name='di.wav', piece=1000):
    p.begin(name, len(x))
    raw = array.array('f', x).tobytes()
    for k in range(0, len(raw), piece * 4):
        p.chunk(base64.b64encode(raw[k:k + piece * 4]).decode())
    return p.end()


def callback(p, frames):
    """what the stream callback writes: 4 interleaved channels"""
    out = bytearray(frames * RP.CHANNELS * 4)
    p._callback(memoryview(out), frames, None, None)
    a = array.array('f')
    a.frombytes(bytes(out))
    return a


with tempfile.TemporaryDirectory() as d:
    p = RP.Player(d)
    n = 3 * RP.RATE
    x = [0.5 * math.sin(2 * math.pi * 100 * i / RP.RATE) for i in range(n)]
    info = load(p, x)
    check(info['frames'] == n and info['name'] == 'di.wav', 'the file arrives whole, in pieces')
    check(info['start'] == 0 and info['end'] == n, 'it loops whole at first')
    check(0 < len(info['overview']) <= RP.BINS and abs(info['peak'] - 0.5) < 1e-3, 'the overview and the peak')

    out = callback(p, 4096)
    ch = [out[c::4] for c in range(4)]
    check(all(max(map(abs, ch[c])) == 0 for c in (0, 1, 3)), 'only playback 3 carries the sound')
    check(ch[2][0] == 0.0 and abs(ch[2][1000] - x[1000]) < 1e-6, 'faded in at the loop start, then the file as is')
    check(p.state()['pos'] == 4096, 'the position follows')

    # the part [1 s, 1.5 s): the wrap and the fades at both ends
    p.region(RP.RATE, RP.RATE + RP.RATE // 2)
    check(p.state()['pos'] == RP.RATE, 'a new part puts the playhead at its start')
    seg = callback(p, RP.RATE // 2 + 300)[2::4]
    end = RP.RATE // 2
    check(abs(seg[end - 1]) < abs(x[RP.RATE + end - 1]) * 0.01 + 1e-6, 'faded out at the part end')
    check(abs(seg[end]) < 1e-9 and abs(seg[end + 300 - 1]) > 0, 'wraps to the part start, faded in')
    check(p.state()['pos'] == RP.RATE + 300, 'the position wrapped')

    p.region(n - 10, n + 100)
    i2 = p.info()
    check(i2['end'] == n and i2['end'] - i2['start'] >= RP.MIN_REGION, 'a part is at least 0.1 s, inside the file')

    p.region(0, n)
    p.seek(RP.RATE)
    p.gain(-6.0)
    seg = callback(p, 2000)[2::4]
    check(abs(seg[1500] / x[RP.RATE + 1500] - 10 ** (-6 / 20)) < 1e-4, 'the gain scales the sound')
    p.gain(12.0)
    seg = callback(p, 2000)[2::4]
    check(max(map(abs, seg)) <= RP.LIMIT + 1e-6, 'and it clips at full scale')
    check(abs(p.state()['level'] - RP.LIMIT) < 1e-3, 'the meter shows the clipped peak')
    p.gain(99)
    check(p.info()['gain_db'] == RP.GAIN_DB[1], 'the gain stays in its range')

    # kept between runs: the samples, the part, the gain
    p.region(RP.RATE // 2, RP.RATE)
    q = RP.Player(d)
    i3 = q.info()
    check(i3['frames'] == n and i3['name'] == 'di.wav', 'the last file is back after a restart')
    check(i3['start'] == RP.RATE // 2 and i3['end'] == RP.RATE and i3['gain_db'] == RP.GAIN_DB[1],
          'with its part and gain')

    try:
        p.begin('long.wav', RP.MAX_SECONDS * RP.RATE + 1)
        check(False, 'longer than the limit refused')
    except RuntimeError:
        check(True, 'longer than the limit refused')
    try:
        RP.Player('').play(True)
        check(False, 'nothing loaded: no playing')
    except RuntimeError:
        check(True, 'nothing loaded: no playing')

print('%d failed' % failed)
sys.exit(1 if failed else 0)
