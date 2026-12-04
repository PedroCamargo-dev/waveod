"""Take the website's pedal screens (site/images/pedal/) in the PC simulator.

site/shots.txt holds the runs (the format of docs/manual/shots, see tools/manual_shots.py). The pictures are in
English and serve every language of the site; they are committed: the website's build (tools/site.py) does not
run the simulator. {strum} in a line is a synthetic strum of the six open strings, made here (plucked strings,
standard tuning, each a few cents off), for the tuner's six-string view.

    python tools/site_shots.py
"""
import math
import random
import struct
import sys
import wave

from manual_shots import ROOT, run_file

RATE = 44100
# E2 A2 D3 G3 B3 E4 and how far each is off, in cents (some in tune, some not: green and amber on the screen)
STRINGS = ((82.41, 3), (110.0, -8), (146.83, 0), (196.0, 12), (246.94, -4), (329.63, 2))


def strum(path, seconds=3.0):
    """the six open strings plucked 25 ms apart: eight harmonics each, the higher ones dying sooner; mono 16-bit"""
    rnd = random.Random(1)
    n = int(RATE * seconds)
    mix = [0.0] * n
    for k, (f0, cents) in enumerate(STRINGS):
        f = f0 * 2 ** (cents / 1200)
        start = int(0.025 * k * RATE)
        for h in range(1, 9):
            w = 2 * math.pi * f * h / RATE
            amp = rnd.uniform(0.6, 1.0) / h
            decay = math.exp(-(1.2 + 0.6 * h) / RATE)
            ph = rnd.uniform(0, 2 * math.pi)
            g = amp
            for i in range(n - start):
                mix[start + i] += g * math.sin(w * i + ph)
                g *= decay
    peak = max(abs(x) for x in mix) or 1.0
    with wave.open(str(path), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b"".join(struct.pack("<h", int(x / peak * 0.5 * 32767)) for x in mix))


def main() -> int:
    wav = ROOT / "out" / "site_strum.wav"
    wav.parent.mkdir(exist_ok=True)
    strum(wav)
    ok = run_file(ROOT / "site" / "shots.txt", ROOT / "site" / "images" / "pedal", 0, {"strum": wav.as_posix()})
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
