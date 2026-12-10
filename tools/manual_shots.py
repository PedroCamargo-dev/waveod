"""Take the user manual's screenshots (docs/manual/images) in the PC simulator.

Each docs/manual/shots/*.txt holds one simulator run per line: the commands after --out, separated by spaces
(see "Simulator" in the README), with shot:NAME where a picture is taken. Every run starts from the update file's
factory state, so a line builds everything its shots need. Lines starting with # are comments. {strum} in a line is
a synthetic strum of the six open strings, made here (plucked strings, standard tuning, each a few cents off), for
the tuner's six-string view.

    python tools/manual_shots.py                  every file
    python tools/manual_shots.py 02-playing-live  only docs/manual/shots/02-playing-live.txt

tools/site_shots.py runs the same kind of file for the website, once per language (run_file).
"""
import math
import random
import shlex
import struct
import subprocess
import sys
import wave
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
SIM = ROOT / "build" / "host" / ("waveod-sim.exe" if sys.platform == "win32" else "waveod-sim")
FW = ROOT / "blobs" / "QME-200_FW_USB_V1.2.2.bin"
SHOTS = ROOT / "docs" / "manual" / "shots"
IMAGES = ROOT / "docs" / "manual" / "images"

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


def run_file(f: Path, images: Path, lang: int = 0, subst: dict | None = None) -> bool:
    """every run of shot file f, the pictures into images in language lang (0 = English); False on a failure.
    subst: {NAME: text} put in place of {NAME} in the lines (a file the caller made, say)"""
    images.mkdir(parents=True, exist_ok=True)
    for num, line in enumerate(f.read_text(encoding="utf-8-sig").splitlines(), 1):
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        for k, v in (subst or {}).items():
            line = line.replace("{" + k + "}", v)
        cmd = [str(SIM), "--fw", str(FW), "--lang", str(lang), "--out", str(images), *shlex.split(line)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode != 0:
            print(f"{f.name}:{num}: failed\n{r.stderr}", file=sys.stderr)
            return False
        for p in r.stdout.split():
            if p.endswith(".png"):
                Image.open(p).convert("RGB").save(p, "PNG", optimize=True)    # the simulator's are ~20 x larger
                print(Path(p).name)
    return True


def main() -> int:
    names = sys.argv[1:]
    files = [SHOTS / f"{n}.txt" for n in names] if names else sorted(SHOTS.glob("*.txt"))
    wav = ROOT / "out" / "manual_strum.wav"
    wav.parent.mkdir(exist_ok=True)
    strum(wav)
    for f in files:
        if not run_file(f, IMAGES, 0, {"strum": wav.as_posix()}):
            return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
