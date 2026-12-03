"""Re-amping from waveod Studio: a sound file looped into the pedal's effects chain over USB, to try tones without
playing.

The pedal's USB playback channel 3 joins the guitar on its way into the chain (src/engine/audio_engine.c,
docs/architecture.md); playbacks 1 / 2, which go to the outputs after the effects, stay silent here. The page
decodes the file (any format the window's browser reads, at 44.1 kHz, mixed to mono) and sends the samples; this
plays them over and over on the pedal's own port, past the operating system's mixer: Windows sets the pedal up as
a stereo device and its mixer would drop channel 3, so WDM-KS there, Core Audio on macOS (PortAudio, through the
optional sounddevice package).

The pedal takes playback 3 at unity whatever the computer's volume and mute for it (src/usb/usb_audio.c), so the
level reaching the chain is the file's times the gain set here. The last file stays loaded between runs (reamp.f32
and reamp.json in the Studio's folder). What comes back from the chain is metered by level.Capture (webapp.py).
"""
import array
import base64
import json
import os
import sys
import threading

from waveod_studio.i18n import tr

RATE = 44100                    # the pedal's only rate
CHANNELS = 4                    # the pedal's playback: 1 / 2 to the outputs, 3 into the chain, 4 unused
CHANNEL = 2                     # playback 3 (from 0)
MAX_SECONDS = 300
MIN_REGION = RATE // 10         # the shortest loop, 0.1 s
FADE = 220                      # 5 ms in and out at the loop's ends: no click where it wraps
BLOCK = 1024                    # frames per callback (23 ms: the loop's start and stop are that quick)
LIMIT = 0.999                   # clip at USB full scale
GAIN_DB = (-30.0, 12.0)
BINS = 800                      # the waveform's overview
DECAY = 0.85                    # the level meter's fall per block


def _sd():
    """the sounddevice module, or None when it (or PortAudio) is not installed"""
    try:
        import sounddevice
        return sounddevice
    except (ImportError, OSError):
        return None


def _host_api():
    """the PortAudio host API that reaches the pedal without the system's mixer"""
    return 'WDM-KS' if sys.platform == 'win32' else 'Core Audio' if sys.platform == 'darwin' else ''


class Player:
    def __init__(self, folder):
        self._folder = folder
        self._lock = threading.Lock()
        self._mono = array.array('f')
        self._name = ''
        self._peak_file = 0.0
        self._start = self._end = self._pos = 0
        self._db, self._gain = 0.0, 1.0
        self._stream = None
        self._level = 0.0
        self._error = ''
        self._upload = None
        self._restored = False

    # ------------------------------------------------------------------ what the page reads
    def state(self):
        """the light part, read while playing: dict(available, playing, pos, level (peak into the chain, 0..1), error)"""
        self._restore()
        s = self._stream
        if s is not None and not s.active and not self._error:
            self._error = tr('py.reamp_lost')
            self._close_stream()
        return dict(available=_sd() is not None, playing=self._stream is not None, pos=self._pos,
                    level=round(self._level, 4), error=self._error)

    def info(self):
        """the loaded file: dict(name, frames, rate, start, end, gain_db, peak, overview = [[min, max] x BINS])"""
        self._restore()
        with self._lock:
            mono, n = self._mono, len(self._mono)
            d = dict(name=self._name, frames=n, rate=RATE, start=self._start, end=self._end, gain_db=self._db,
                     peak=round(self._peak_file, 4))
        step = max(1, -(-n // BINS)) if n else 1
        ov = []
        for a in range(0, n, step):
            seg = mono[a:a + step]
            ov.append([round(min(seg), 3), round(max(seg), 3)])
        d['overview'] = ov
        return dict(d, **self.state())

    # ------------------------------------------------------------------ the file, sent by the page in pieces
    def begin(self, name, frames):
        frames = int(frames)
        if frames <= 0:
            raise RuntimeError(tr('py.reamp_empty'))
        if frames > MAX_SECONDS * RATE:
            raise RuntimeError(tr('py.reamp_too_long', minutes=MAX_SECONDS // 60))
        self._upload = (str(name)[:120], frames, array.array('f'))

    def chunk(self, data):
        """float32 little-endian samples, base64"""
        if self._upload is None:
            raise RuntimeError(tr('py.reamp_empty'))
        a = array.array('f')
        a.frombytes(base64.b64decode(data))
        if sys.byteorder != 'little':
            a.byteswap()
        self._upload[2].extend(a)

    def end(self):
        if self._upload is None:
            raise RuntimeError(tr('py.reamp_empty'))
        name, frames, mono = self._upload
        self._upload = None
        if len(mono) != frames:
            raise RuntimeError(tr('py.reamp_empty'))
        self._set_file(name, mono)
        self._save(samples=True)
        return self.info()

    def _set_file(self, name, mono, start=0, end=None):
        peak = max(max(mono), -min(mono)) if len(mono) else 0.0
        with self._lock:
            self._mono, self._name, self._peak_file = mono, name, peak
            self._start, self._end = 0, len(mono)
            self._pos = 0
        if end is not None:
            self._set_region(start, end)

    # ------------------------------------------------------------------ the loop
    def play(self, on):
        self._restore()
        if not on:
            self._close_stream()
            return self.state()
        if self._stream is not None:
            return self.state()
        if not len(self._mono):
            raise RuntimeError(tr('py.reamp_empty'))
        sd = _sd()
        if sd is None:
            raise RuntimeError(tr('py.reamp_no_audio'))
        dev = self._find(sd)
        if dev is None:                             # plugged in after PortAudio listed the devices: list again
            sd._terminate()
            sd._initialize()
            dev = self._find(sd)
        if dev is None:
            raise RuntimeError(tr('py.reamp_no_port'))
        self._error = ''
        self._level = 0.0
        try:
            s = sd.RawOutputStream(samplerate=RATE, blocksize=BLOCK, device=dev, channels=CHANNELS, dtype='float32',
                                   latency='high', callback=self._callback)
            s.start()
        except Exception as e:                      # noqa: BLE001 - PortAudio's errors, for the user
            raise RuntimeError(tr('py.reamp_open', error=str(e))) from None
        self._stream = s
        return self.state()

    def seek(self, pos):
        with self._lock:
            self._pos = min(max(int(pos), self._start), self._end - 1)
        return self.state()

    def region(self, start, end):
        self._set_region(start, end)
        self._save()
        return self.info()

    def _set_region(self, start, end):
        with self._lock:
            n = len(self._mono)
            start = min(max(int(start), 0), max(0, n - MIN_REGION))
            end = min(max(int(end), start + MIN_REGION), n)
            self._start, self._end = start, end
            if not start <= self._pos < end:
                self._pos = start

    def gain(self, db):
        db = min(max(float(db), GAIN_DB[0]), GAIN_DB[1])
        self._db, self._gain = db, 10 ** (db / 20)
        self._save()
        return self.state()

    def close(self):
        self._close_stream()

    def _close_stream(self):
        s, self._stream = self._stream, None
        if s is not None:
            try:
                s.close(ignore_errors=True)
            except Exception:                       # noqa: BLE001 - gone with the device
                pass
        self._level = 0.0

    @staticmethod
    def _find(sd):
        want = _host_api()
        apis = sd.query_hostapis()
        for i, d in enumerate(sd.query_devices()):
            if (d['max_output_channels'] >= CHANNELS and 'matribox' in d['name'].lower()
                    and want in apis[d['hostapi']]['name']):
                return i
        return None

    def _callback(self, outdata, frames, time_info, status):
        seg = self._take(frames)
        out = array.array('f', bytes(frames * CHANNELS * 4))
        out[CHANNEL::CHANNELS] = seg
        outdata[:] = out.tobytes()

    def _take(self, frames):
        """the next frames of the loop, faded at its ends, times the gain, clipped; the meter follows"""
        with self._lock:
            mono, a, b, pos, g = self._mono, self._start, self._end, self._pos, self._gain
            out = array.array('f')
            n = frames
            while n > 0 and b > a:
                k = min(n, b - pos)
                seg = mono[pos:pos + k]
                if pos < a + FADE or pos + k > b - FADE:
                    seg = array.array('f', (v * min(1.0, (pos + i - a + 1) / FADE, (b - pos - i) / FADE)
                                            for i, v in enumerate(seg)))
                out.extend(seg)
                pos += k
                n -= k
                if pos >= b:
                    pos = a
            self._pos = pos
        if len(out) < frames:
            out.extend(array.array('f', bytes((frames - len(out)) * 4)))
        if g != 1.0 or self._peak_file > LIMIT:
            out = array.array('f', (min(LIMIT, max(-LIMIT, g * v)) for v in out))
        peak = max(max(out), -min(out))
        self._level = max(peak, self._level * DECAY)
        return out

    # ------------------------------------------------------------------ kept between runs
    def _paths(self):
        return os.path.join(self._folder, 'reamp.f32'), os.path.join(self._folder, 'reamp.json')

    def _save(self, samples=False):
        if not self._folder:
            return
        raw, meta = self._paths()
        try:
            os.makedirs(self._folder, exist_ok=True)
            if samples:
                with open(raw + '.tmp', 'wb') as f:
                    self._mono.tofile(f)
                os.replace(raw + '.tmp', raw)
            with open(meta + '.tmp', 'w', encoding='utf-8') as f:
                json.dump(dict(name=self._name, frames=len(self._mono), start=self._start, end=self._end,
                               gain_db=self._db), f, ensure_ascii=False)
            os.replace(meta + '.tmp', meta)
        except OSError:
            pass                                    # only a convenience

    def _restore(self):
        if self._restored:
            return
        self._restored = True
        if not self._folder:
            return
        raw, meta = self._paths()
        try:
            with open(meta, encoding='utf-8') as f:
                m = json.load(f)
            mono = array.array('f')
            with open(raw, 'rb') as f:
                mono.frombytes(f.read())
            if len(mono) != int(m['frames']) or not len(mono):
                return
            self._set_file(str(m.get('name', '')), mono, int(m.get('start', 0)), int(m.get('end', len(mono))))
            db = min(max(float(m.get('gain_db', 0.0)), GAIN_DB[0]), GAIN_DB[1])
            self._db, self._gain = db, 10 ** (db / 20)
        except (OSError, ValueError, KeyError, TypeError):
            pass
