"""Take the user manual's screenshots (docs/manual/images) in the PC simulator.

Each docs/manual/shots/*.txt holds one simulator run per line: the commands after --out, separated by spaces
(see "Simulator" in the README), with shot:NAME where a picture is taken. Every run starts from the update file's
factory state, so a line builds everything its shots need. Lines starting with # are comments.

    python tools/manual_shots.py                  every file
    python tools/manual_shots.py 02-playing-live  only docs/manual/shots/02-playing-live.txt

tools/site_shots.py runs the same kind of file for the website, once per language (run_file).
"""
import shlex
import subprocess
import sys
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
SIM = ROOT / "build" / "host" / ("waveod-sim.exe" if sys.platform == "win32" else "waveod-sim")
FW = ROOT / "blobs" / "QME-200_FW_USB_V1.2.2.bin"
SHOTS = ROOT / "docs" / "manual" / "shots"
IMAGES = ROOT / "docs" / "manual" / "images"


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
    for f in files:
        if not run_file(f, IMAGES):
            return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
