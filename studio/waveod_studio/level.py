"""Preset volume levelling: every preset as loud as the others, measured by the Studio with the re-amp loop.

The re-amp loop (reamp.py) plays the same sound into the chain of each preset in turn; the pedal's USB recording
3 / 4 (the chain after the preset volume, before the global EQ, the drums and MASTER: src/engine/audio_engine.c
post_chain) comes back over USB, and its loudness is measured as ITU-R BS.1770 does: K-weighted, the two channels'
powers summed, 400 ms blocks with 75 % overlap, the absolute gate at -70 LUFS and the relative one 10 LU under.
The preset volume is a plain gain after the chain (volume x 0.02, 50 = unity), so one measurement gives the volume
that reaches a target: volume x 10^((target - measured) / 20), 0..100 (at most +6 dB over unity).

    cap = Capture()                                  # the pedal's recording channels (WDM-KS / Core Audio)
    r = measure(pedal, player, cap, [216, 217])      # each preset loaded and played; the active one again after
    apply(pedal, [dict(index=216, volume=44)], path) # the volumes written; path keeps the old ones for undo()

Nothing is measured while the pedal holds unsaved edits (loading a preset would drop them). Between presets the
loop stops and the chain falls quiet first, so a delay or reverb tail of one preset (spillover) is not measured
with the next. Each preset hears the loop from its start: the first SETTLE seconds are left out, then whole loops
are measured (at least MIN_SECONDS), so every preset is measured on the same sound.
"""
import collections
import datetime
import json
import math
import os
import threading
import time

from waveod_studio import reamp as RP
from waveod_studio import wvpreset as WP
from waveod_studio.i18n import tr

RATE = RP.RATE
REC_CHANNELS = 6                # the pedal's recording: 1 / 2 dry or processed, 3 / 4 processed, 5 / 6 the mix
TAP = (2, 3)                    # recording 3 / 4 (from 0): after the preset volume, before the global EQ and MASTER
BLOCK = 1024
SUB = RATE // 10                # the meter's step, 100 ms
GATE_BLOCK = 4                  # BS.1770 blocks: 400 ms, a new one every 100 ms
ABS_GATE, REL_GATE = -70.0, -10.0
MOMENTARY, SHORT = 4, 30        # 400 ms, 3 s
SILENT = -60.0                  # LUFS: quieter than this is left as it is (nothing to level)
QUIET = -55.0                   # LUFS (momentary): the chain is quiet enough to load the next preset
QUIET_TIMEOUT = 8.0             # s: a preset that never falls quiet (an oscillating delay) is loaded over anyway
LOAD_WAIT = 0.3                 # s after the load before the loop starts again
SETTLE = 1.5                    # s of the loop left out after the load: delays and reverbs fill up
MIN_SECONDS = 3.0
UNITY, VOL_MAX = 50, 100
UNDO_FILE = 'level_undo.json'


class LevelError(RuntimeError):
    pass


# ---------------------------------------------------------------------------------------------- the meter
def kweight(fs):
    """BS.1770's K-weighting at any rate, from its analog prototype (the high shelf and the high-pass as libebur128
    derives them): [(b, a) shelf, (b, a) high-pass]; at 48 kHz these are the coefficients the standard lists"""
    f0, g, q = 1681.974450955533, 3.999843853973347, 0.7071752369554196
    k = math.tan(math.pi * f0 / fs)
    vh = 10 ** (g / 20)
    vb = vh ** 0.4996667741545416
    a0 = 1 + k / q + k * k
    shelf = ((vh + vb * k / q + k * k) / a0, 2 * (k * k - vh) / a0, (vh - vb * k / q + k * k) / a0), \
            (1.0, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0)
    f0, q = 38.13547087602444, 0.5003270373238773
    k = math.tan(math.pi * f0 / fs)
    a0 = 1 + k / q + k * k
    hp = (1.0, -2.0, 1.0), (1.0, 2 * (k * k - 1) / a0, (1 - k / q + k * k) / a0)
    return [shelf, hp]


def lufs(power):
    """the loudness of a mean K-weighted power (summed over the channels), or None for silence"""
    return -0.691 + 10 * math.log10(power) if power > 0 else None


def integrated(subs):
    """gated loudness (BS.1770) of 100 ms powers: 400 ms blocks overlapping by 75 %; None when all are gated out"""
    blocks = [sum(subs[i:i + GATE_BLOCK]) / GATE_BLOCK for i in range(len(subs) - GATE_BLOCK + 1)]
    loud = [b for b in blocks if b > 0 and lufs(b) > ABS_GATE]
    if not loud:
        return None
    rel = lufs(sum(loud) / len(loud)) + REL_GATE
    kept = [b for b in loud if lufs(b) > rel]
    return lufs(sum(kept) / len(kept))


class KMeter:
    """the K-weighted power of a stereo pair, one value per 100 ms (the two channels' mean squares summed), and the
    sample peak"""

    def __init__(self, fs=RATE):
        (self._s, self._sa), (self._h, self._ha) = kweight(fs)
        self._z = [[0.0] * 4, [0.0] * 4]
        self._acc, self._n = 0.0, 0
        self.subs = []                  # the 100 ms powers (the capture trims old ones outside its windows)
        self.total = 0                  # 100 ms powers made so far, never trimmed: windows and waits count with it
        self.peak = 0.0

    def _filter(self, x, z):
        """the squares of x through the two biquads (transposed direct form II)"""
        b0, b1, b2 = self._s
        _, a1, a2 = self._sa
        c0, c1, c2 = self._h
        _, d1, d2 = self._ha
        s1, s2, t1, t2 = z
        out = [0.0] * len(x)
        for i, v in enumerate(x):
            y = b0 * v + s1
            s1 = b1 * v - a1 * y + s2
            s2 = b2 * v - a2 * y
            w = c0 * y + t1
            t1 = c1 * y - d1 * w + t2
            t2 = c2 * y - d2 * w
            out[i] = w * w
        z[:] = (s1, s2, t1, t2)
        return out

    def feed(self, left, right):
        if not len(left):
            return
        self.peak = max(self.peak, max(left), -min(left), max(right), -min(right))
        sq = [a + b for a, b in zip(self._filter(left, self._z[0]), self._filter(right, self._z[1]))]
        i, n = 0, len(sq)
        while i < n:
            k = min(n - i, SUB - self._n)
            self._acc += sum(sq[i:i + k])
            self._n += k
            i += k
            if self._n == SUB:
                self.subs.append(self._acc / SUB)
                self.total += 1
                self._acc, self._n = 0.0, 0


# ---------------------------------------------------------------------------------------------- the capture
class Capture:
    """the pedal's recording 3 / 4 read over USB (the same port as the re-amp loop, past the system's mixer),
    K-weighted as it arrives: the live meter, quiet waits and measurement windows"""

    def __init__(self):
        self._lock = threading.Lock()
        self._q = collections.deque()
        self._wake = threading.Event()
        self._stream = None
        self._thread = None
        self._meter = KMeter()
        self._mark = None               # meter.total when a measurement window began
        self._wpeak = 0.0
        self._error = ''

    @property
    def running(self):
        return self._stream is not None

    def start(self):
        """open the pedal's recording (an error is kept for state() and raised)"""
        if self._stream is not None:
            return
        sd = RP._sd()
        if sd is None:
            raise LevelError(tr('py.reamp_no_audio'))
        dev = self._find(sd)
        if dev is None:
            sd._terminate()
            sd._initialize()
            dev = self._find(sd)
        if dev is None:
            self._error = tr('py.level_no_input')
            raise LevelError(self._error)
        with self._lock:
            self._meter, self._mark, self._wpeak = KMeter(), None, 0.0
            self._q.clear()
        try:
            s = sd.RawInputStream(samplerate=RATE, blocksize=BLOCK, device=dev, channels=REC_CHANNELS,
                                  dtype='float32', latency='high', callback=self._callback)
            s.start()
        except Exception as e:                      # noqa: BLE001 - PortAudio's errors, for the user
            self._error = tr('py.level_open', error=str(e))
            raise LevelError(self._error) from None
        self._error = ''
        self._stream = s
        self._thread = threading.Thread(target=self._work, daemon=True)
        self._thread.start()

    def close(self):
        s, self._stream = self._stream, None
        if s is not None:
            try:
                s.close(ignore_errors=True)
            except Exception:                       # noqa: BLE001 - gone with the device
                pass
        self._wake.set()
        t, self._thread = self._thread, None
        if t is not None:
            t.join(2.0)

    def state(self):
        """dict(on, short (3 s), momentary (400 ms) in LUFS or None, peak (dBFS since the start) or None, error)"""
        s = self._stream
        if s is not None and not s.active and not self._error:
            self._error = tr('py.level_lost')
            self.close()
        with self._lock:
            subs, peak = self._meter.subs, self._meter.peak

            def last(n):
                return lufs(sum(subs[-n:]) / n) if len(subs) >= n else None
            short, mom = last(SHORT), last(MOMENTARY)
        rnd = (lambda v: None if v is None else round(v, 1))
        return dict(on=self._stream is not None, short=rnd(short), momentary=rnd(mom),
                    peak=round(20 * math.log10(peak), 1) if peak > 0 else None, error=self._error)

    def begin(self):
        """a measurement window starts with the next 100 ms"""
        with self._lock:
            self._mark = self._meter.total
            self._wpeak = 0.0

    def end(self):
        """the window's (integrated LUFS or None, sample peak in dBFS or None)"""
        with self._lock:
            n = self._meter.total - self._mark if self._mark is not None else 0
            subs = self._meter.subs[-n:] if n else []        # nothing is trimmed while a window is open
            peak, self._mark = self._wpeak, None
        return integrated(subs), (20 * math.log10(peak) if peak > 0 else None)

    def counted(self):
        """100 ms steps in the window so far"""
        with self._lock:
            return self._meter.total - self._mark if self._mark is not None else 0

    def momentary(self):
        with self._lock:
            subs = self._meter.subs
            return lufs(sum(subs[-MOMENTARY:]) / MOMENTARY) if len(subs) >= MOMENTARY else 0.0

    def wait_quiet(self, level=QUIET, timeout=QUIET_TIMEOUT, sleep=time.sleep):
        """until the momentary loudness, over 100 ms steps that all came after the call, falls under level, or
        timeout; True when quiet"""
        with self._lock:
            start = self._meter.total
        waited = 0.0
        while waited < timeout:
            sleep(0.1)
            waited += 0.1
            with self._lock:
                fresh = self._meter.total - start
            m = self.momentary()
            if fresh >= MOMENTARY + 1 and (m is None or m < level):
                return True
            if self._stream is None:
                raise LevelError(self._error or tr('py.level_lost'))
        return False

    def wait_window(self, subs, timeout, sleep=time.sleep, cancel=None):
        """until the window holds `subs` 100 ms steps; False when cancelled"""
        waited = 0.0
        while self.counted() < subs:
            if cancel and cancel():
                return False
            if self._stream is None:
                raise LevelError(self._error or tr('py.level_lost'))
            if waited > timeout:
                raise LevelError(tr('py.level_stalled'))
            sleep(0.05)
            waited += 0.05
        return True

    @staticmethod
    def _find(sd):
        want = RP._host_api()
        apis = sd.query_hostapis()
        for i, d in enumerate(sd.query_devices()):
            if (d['max_input_channels'] >= REC_CHANNELS and 'matribox' in d['name'].lower()
                    and want in apis[d['hostapi']]['name']):
                return i
        return None

    def _callback(self, indata, frames, time_info, status):
        self._q.append(bytes(indata))
        self._wake.set()

    def _work(self):
        import array
        while self._stream is not None:
            self._wake.wait(0.2)
            self._wake.clear()
            while self._q:
                x = array.array('f', self._q.popleft())
                self.feed(x[TAP[0]::REC_CHANNELS], x[TAP[1]::REC_CHANNELS])

    def feed(self, left, right):
        """recording 3 / 4 samples into the meter (the capture's thread; the tests call it directly). Only this
        thread changes the meter; readers take its 100 ms values under the lock"""
        meter = self._meter
        pk = max(max(left), -min(left), max(right), -min(right)) if len(left) else 0.0
        meter.feed(left, right)                     # the filtering, outside the lock
        with self._lock:
            if self._mark is not None:
                self._wpeak = max(self._wpeak, pk)
            elif len(meter.subs) > 4 * SHORT:       # no window: only the live meter's last seconds are kept
                del meter.subs[:-SHORT]


# ---------------------------------------------------------------------------------------------- the run
def plan_seconds(player_info, count):
    """how long measure() takes for count presets (s): the loop's length and the measured part per preset"""
    loop = max(1, player_info['end'] - player_info['start']) / RATE
    loops = max(1, math.ceil(MIN_SECONDS / loop - 1e-9))
    window = loops * loop
    return dict(loop=round(loop, 2), window=round(window, 2),
                total=round(count * (window + SETTLE + LOAD_WAIT + 1.0), 1))


def measure(pedal, player, cap, indices, progress=None, cancel=None, sleep=time.sleep, discard=False):
    """each preset of indices loaded and played with the re-amp loop, its loudness measured; the preset that was
    active is loaded again after. dict(rows=[dict(index, label, name, volume, lufs, peak)], loop, window,
    cancelled). progress(done, total, name). discard: the user let the active preset's unsaved edits go"""
    info = pedal.info()
    if info.get('modified') and not discard:        # before anything is loaded (and before the finally below)
        raise LevelError(tr('py.level_modified'))
    pinfo = player.info()
    if not pinfo.get('frames'):
        raise LevelError(tr('py.level_no_sound'))
    plan = plan_seconds(pinfo, len(indices))
    want = max(GATE_BLOCK, int(round(plan['window'] * 10)))
    active = info['active']
    opened = not cap.running
    if opened:
        cap.start()
    rows, cancelled = [], False
    try:
        for n, idx in enumerate(indices):
            if cancel and cancel():
                cancelled = True
                break
            pr = WP.Preset.decode(pedal.get(idx)[1])
            if progress:
                progress(n, len(indices), '%s %s' % (WP.preset_label(idx), pr.name))
            player.play(False)
            cap.wait_quiet(sleep=sleep)
            pedal.load(idx)
            sleep(LOAD_WAIT)
            player.seek(pinfo['start'])
            player.play(True)
            sleep(SETTLE)
            cap.begin()
            if not cap.wait_window(want, timeout=plan['window'] * 3 + 5, sleep=sleep, cancel=cancel):
                cap.end()
                cancelled = True
                break
            loud, peak = cap.end()
            rows.append(dict(index=idx, label=WP.preset_label(idx), name=pr.name, volume=pr.volume,
                             lufs=None if loud is None else round(loud, 2),
                             peak=None if peak is None else round(peak, 1)))
        if progress and not cancelled:
            progress(len(indices), len(indices), '')
    finally:
        player.play(False)
        try:
            cap.wait_quiet(sleep=sleep, timeout=3.0)
            pedal.load(active)
        finally:
            if opened:
                cap.close()
    return dict(rows=rows, loop=plan['loop'], window=plan['window'], cancelled=cancelled)


def _guard(pedal, indexes, discard):
    """writing the active preset reloads it: refused while it has unsaved edits, unless the user let them go"""
    info = pedal.info()
    if info.get('modified') and info.get('active') in indexes and not discard:
        raise LevelError(tr('py.level_unsaved_active'))


def apply(pedal, changes, undo_path, discard=False):
    """changes [dict(index, volume)] written into the stored presets (the active one is reloaded: discard = the
    user let its unsaved edits go); the old volumes go to undo_path first. The number written"""
    _guard(pedal, [int(c['index']) for c in changes], discard)
    todo = []
    for c in changes:
        idx, vol = int(c['index']), max(0, min(VOL_MAX, int(c['volume'])))
        pr = WP.Preset.decode(pedal.get(idx)[1])
        if pr.volume != vol:
            todo.append((idx, pr, pr.volume, vol))
    if not todo:
        return 0
    entries = [dict(index=i, name=pr.name, old=old, new=new) for i, pr, old, new in todo]
    os.makedirs(os.path.dirname(undo_path) or '.', exist_ok=True)
    with open(undo_path, 'w', encoding='utf-8') as f:
        json.dump(dict(created=datetime.datetime.now().isoformat(timespec='seconds'), entries=entries), f, indent=1)
    for i, pr, _old, new in todo:
        pr.volume = new
        pedal.put(i, pr.encode())
    return len(todo)


def undo_info(undo_path):
    """the last levelling written: dict(created, count) or None"""
    try:
        with open(undo_path, encoding='utf-8') as f:
            d = json.load(f)
        return dict(created=d['created'], count=len(d['entries']))
    except (OSError, ValueError, KeyError):
        return None


def undo(pedal, undo_path, discard=False):
    """the old volumes back, where the preset still has the volume the levelling gave it (one changed since is
    left alone): dict(restored, skipped)"""
    try:
        with open(undo_path, encoding='utf-8') as f:
            entries = json.load(f)['entries']
    except (OSError, ValueError, KeyError):
        raise LevelError(tr('py.level_no_undo')) from None
    _guard(pedal, [int(e['index']) for e in entries], discard)
    restored = skipped = 0
    for e in entries:
        pr = WP.Preset.decode(pedal.get(int(e['index']))[1])
        if pr.volume != e['new'] or pr.name != e['name']:
            skipped += 1
            continue
        pr.volume = e['old']
        pedal.put(int(e['index']), pr.encode())
        restored += 1
    os.remove(undo_path)
    return dict(restored=restored, skipped=skipped)
