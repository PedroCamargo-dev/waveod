"""Take the website's pedal screens (site/images/pedal/) in the PC simulator.

site/shots.txt holds the runs (the format of docs/manual/shots, see tools/manual_shots.py). The pictures are in
English and serve every language of the site; they are committed: the website's build (tools/site.py) does not
run the simulator. {strum} in a line is the synthetic strum of tools/manual_shots.py, for the tuner's six-string
view.

    python tools/site_shots.py
"""
import sys

from manual_shots import ROOT, run_file, strum

def main() -> int:
    wav = ROOT / "out" / "site_strum.wav"
    wav.parent.mkdir(exist_ok=True)
    strum(wav)
    ok = run_file(ROOT / "site" / "shots.txt", ROOT / "site" / "images" / "pedal", 0, {"strum": wav.as_posix()})
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
