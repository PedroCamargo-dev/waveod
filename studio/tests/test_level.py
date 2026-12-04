"""Preset volume levelling (level.py) without a pedal: the K-weighting against BS.1770's own numbers, the gated
loudness of known tones, a measuring run against a pretend pedal / loop / capture, apply and undo.
python tests/test_level.py"""
import math
import os
import sys
import tempfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from waveod_studio import i18n, level as LV, wvpreset as WP     # noqa: E402

i18n.set_language('en')
failed = 0


def check(cond, what):
    global failed
    print('ok   ' if cond else 'FAIL ', what)
    if not cond:
        failed += 1


def near(a, b, tol):
    return a is not None and abs(a - b) <= tol


def tone(db, seconds, f=997.0, fs=LV.RATE):
    a = 10 ** (db / 20)
    return [a * math.sin(2 * math.pi * f * i / fs) for i in range(int(seconds * fs))]


def loudness(left, right):
    m = LV.KMeter()
    for i in range(0, len(left), 4410):
        m.feed(left[i:i + 4410], right[i:i + 4410])
    return LV.integrated(m.subs)


# ---------------------------------------------------------------- the filters at 48 kHz: the standard's table
(sb, sa), (hb, ha) = LV.kweight(48000)
want_s = (1.53512485958697, -2.69169618940638, 1.19839281085285), (1.0, -1.69065929318241, 0.73248077421585)
want_h = (1.0, -2.0, 1.0), (1.0, -1.99004745483398, 0.99007225036621)
check(all(abs(x - y) < 1e-8 for x, y in zip(sb + sa, want_s[0] + want_s[1])), 'shelf at 48 kHz = BS.1770 table 1')
check(all(abs(x - y) < 1e-8 for x, y in zip(hb + ha, want_h[0] + want_h[1])), 'high-pass at 48 kHz = BS.1770 table 2')

# ---------------------------------------------------------------- known tones at 44.1 kHz
x, z = tone(-20, 5), [0.0] * int(5 * LV.RATE)
one = loudness(x, z)
check(near(one, -23.0, 0.05), '997 Hz at -20 dBFS on one channel: %.3f LUFS (want -23.0)' % one)
both = loudness(x, x)
check(near(both, -20.0, 0.05), 'the same on both channels: %.3f LUFS (want -20.0)' % both)
edge = one + 10 * math.log10(48.5 / 50)        # 47 whole blocks + the 3 that hold 3 / 2 / 1 steps of the tone
gated = loudness(x + [0.0] * len(x), z + z)
check(near(gated, edge, 0.01), '5 s of silence after it are gated out (the edge blocks count): %.3f (want %.3f)' % (gated, edge))
quiet = tone(-50, 5)
mix = loudness(x + quiet, z + z)
check(near(mix, edge, 0.01), 'a part 30 dB under is under the relative gate: %.3f' % mix)
close = tone(-24, 5)
both_parts = loudness(x + close, z + z)
want = -0.691 + 10 * math.log10((10 ** ((one + 0.691) / 10) + 10 ** ((one - 4 + 0.691) / 10)) / 2)
check(near(both_parts, want, 0.05), 'a part 4 dB under counts: %.3f (want %.3f)' % (both_parts, want))
check(LV.integrated([0.0] * 50) is None, 'silence: no loudness')

# the capture's window: what end() gives for what feed() got, the live meter trimmed outside windows
cap = LV.Capture()
cap.feed(z[:44100], z[:44100])
cap.begin()
for i in range(0, len(x), 1024):
    cap.feed(x[i:i + 1024], x[i:i + 1024])
loud, peak = cap.end()
check(near(loud, -20.0, 0.05) and near(peak, -20.0, 0.01), 'capture window: %.3f LUFS, peak %.2f dBFS' % (loud, peak))
st = cap.state()
check(near(st['short'], -20.0, 0.05) and st['on'] is False, 'live meter short-term %s' % st['short'])
for i in range(0, len(x), 1024):
    cap.feed(x[i:i + 1024], x[i:i + 1024])
check(len(cap._meter.subs) <= 4 * LV.SHORT, 'outside a window only the last seconds are kept (%d)' % len(cap._meter.subs))

# a long window (26 s, longer than what is kept outside one), then the wait for quiet: it must see the silence at
# once (the trimming after the window does not hide the fresh 100 ms steps), not run into its timeout
cap = LV.Capture()
cap._stream = True                                  # pretend it is open: the waits check that
loud26 = tone(-20, 26)
cap.begin()
for i in range(0, len(loud26), 1024):
    cap.feed(loud26[i:i + 1024], loud26[i:i + 1024])
loud, _ = cap.end()
check(near(loud, -20.0, 0.05), 'a 26 s window: %.3f LUFS' % loud)
waited = [0.0]
quiet = [0.0] * 4410


def feed_silence(s):
    waited[0] += s
    cap.feed(quiet, quiet)
ok = cap.wait_quiet(sleep=feed_silence)
check(ok and waited[0] < 1.0, 'quiet seen %.1f s after the loop stops (timeout %.0f s)' % (waited[0], LV.QUIET_TIMEOUT))
cap._stream = None


# ---------------------------------------------------------------- a run against pretend hardware
def preset(name, vol):
    main = bytes([vol, 0, 120, 0, 0, 0, 0]) + bytes(WP.SLOTS)
    return WP.Preset(chunks=[(WP.NAME, name.encode()), (WP.MAIN, main)]).encode()


class Pedal:
    def __init__(self, presets, base, active=5, modified=False):
        self.store = dict(presets)                  # index -> bytes
        self.base = base                            # index -> LUFS at unity (volume 50)
        self.active, self.modified = active, modified
        self.loads, self.puts = [], []

    def info(self):
        return dict(active=self.active, modified=self.modified)

    def get(self, i):
        return 0, self.store[i]

    def load(self, i):
        self.loads.append(i)
        self.active = i

    def put(self, i, data):
        self.puts.append(i)
        self.store[i] = bytes(data)

    def loud(self):
        """what the chain plays now (None: silent)"""
        b = self.base.get(self.active)
        vol = WP.Preset.decode(self.store[self.active]).volume
        return None if b is None or not vol else b + 20 * math.log10(vol / 50)


class Player:
    def __init__(self):
        self.playing, self.log = False, []

    def info(self):
        return dict(frames=44100 * 2, start=0, end=44100 * 2)

    def play(self, on):
        self.playing = on
        self.log.append('play' if on else 'stop')

    def seek(self, pos):
        self.log.append('seek %d' % pos)


class Cap:
    def __init__(self, pedal, player):
        self.pedal, self.player, self.running, self.window, self.opened = pedal, player, False, 0, 0

    def start(self):
        self.running = True
        self.opened += 1

    def close(self):
        self.running = False

    def wait_quiet(self, level=LV.QUIET, timeout=LV.QUIET_TIMEOUT, sleep=None):
        assert not self.player.playing, 'loaded while the loop played'
        return True

    def begin(self):
        assert self.player.playing
        self.window += 1

    def wait_window(self, subs, timeout, sleep=None, cancel=None):
        self.subs = subs
        return not (cancel and cancel())

    def end(self):
        lo = self.pedal.loud()
        return lo, None if lo is None else lo + 9


store = {5: preset('HOME', 50), 10: preset('LOUD', 50), 11: preset('QUIET', 80), 12: preset('SILENT', 50)}
ped = Pedal(store, {5: -20.0, 10: -12.0, 11: -26.0, 12: None})
pl = Player()
cap = Cap(ped, pl)
prog = []
r = LV.measure(ped, pl, cap, [10, 11, 12], lambda d, t, w: prog.append((d, t, w)), sleep=lambda s: None)
rows = {x['index']: x for x in r['rows']}
check(ped.loads == [10, 11, 12, 5], 'loaded in turn, then the active one again: %s' % ped.loads)
check(near(rows[10]['lufs'], -12.0, 0.01) and near(rows[11]['lufs'], -26.0 + 20 * math.log10(1.6), 0.01),
      'loudness per preset: %s / %s' % (rows[10]['lufs'], rows[11]['lufs']))
check(rows[12]['lufs'] is None and rows[11]['volume'] == 80 and rows[10]['name'] == 'LOUD', 'silent, volume, name')
check(cap.subs == 40 and r['window'] == 4.0, 'a 2 s loop is measured twice (at least 3 s): %d steps' % cap.subs)
check(pl.log.count('seek 0') == 3 and pl.log[-1] == 'stop' and not cap.running and cap.opened == 1,
      'the loop from its start for each preset, stopped after, the capture closed')
check(prog[0] == (0, 3, '03C LOUD') and prog[-1] == (3, 3, ''), 'progress names the preset: %s' % prog[0][2])

ped2 = Pedal(store, {5: -20.0}, modified=True)
try:
    LV.measure(ped2, pl, Cap(ped2, pl), [10], sleep=lambda s: None)
    check(False, 'unsaved edits refused')
except LV.LevelError:
    check(ped2.loads == [], 'unsaved edits: refused before anything is loaded')

ped3 = Pedal(store, {5: -20.0, 10: -12.0, 11: -20.0})
n = [0]


def stop_after_one():
    n[0] += 1
    return n[0] > 2
pl3 = Player()
r3 = LV.measure(ped3, pl3, Cap(ped3, pl3), [10, 11], cancel=stop_after_one, sleep=lambda s: None)
check(r3['cancelled'] and len(r3['rows']) == 1 and ped3.loads[-1] == 5, 'cancelled: what was measured, active again')

plan = LV.plan_seconds(dict(start=0, end=44100 * 10), 4)
check(plan['loop'] == 10 and plan['window'] == 10, 'a 10 s loop is measured once')

# ---------------------------------------------------------------- apply and undo
with tempfile.TemporaryDirectory() as tmp:
    path = os.path.join(tmp, LV.UNDO_FILE)
    n = LV.apply(ped, [dict(index=10, volume=20), dict(index=11, volume=80), dict(index=12, volume=130)], path)
    vols = {i: WP.Preset.decode(ped.store[i]).volume for i in (10, 11, 12)}
    check(n == 2 and vols == {10: 20, 11: 80, 12: 100}, 'apply: changed ones written, clamped to 100: %s' % vols)
    check(near(ped.loud() if ped.active == 10 else -12.0 + 20 * math.log10(20 / 50), -12.0 - 7.96, 0.01),
          'volume 20 is 7.96 dB under unity')
    check(LV.undo_info(path)['count'] == 2, 'undo file kept')
    p = WP.Preset.decode(ped.store[12])
    p.volume = 90                                   # changed on the pedal since: left alone
    ped.store[12] = p.encode()
    u = LV.undo(ped, path)
    vols = {i: WP.Preset.decode(ped.store[i]).volume for i in (10, 11, 12)}
    check(u == dict(restored=1, skipped=1) and vols == {10: 50, 11: 80, 12: 90}, 'undo: %s %s' % (u, vols))
    check(LV.undo_info(path) is None, 'undo file gone')
    ped.modified, ped.active = True, 10
    try:
        LV.apply(ped, [dict(index=10, volume=30)], path)
        check(False, 'writing the active preset with unsaved edits refused')
    except LV.LevelError:
        check(True, 'writing the active preset with unsaved edits refused')
    check(LV.apply(ped, [dict(index=10, volume=30)], path, discard=True) == 1, '... done when the user let them go')
    ped.active = 5
    check(LV.apply(ped, [dict(index=11, volume=60)], path) == 1, 'unsaved edits of another preset: not in the way')

print('%d failed' % failed)
sys.exit(1 if failed else 0)
