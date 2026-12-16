"""The Tuner group of the settings opens its page, and its first row opens the tuner.

    python tools/check_settings_tuner.py [--sim PATH] [--fw PATH]

Regression for v0.6.7 (fixed by f39c3b0): the settings list refactor (d528125) left the Tuner card with
open = R_TUNER, so a second tap on the group went straight to the tuner and its settings (A4 reference, Sound
while tuning, Tuner view) had no screen. The simulator prints the screen's number and its labels (command ui);
this script taps GLOBAL and the Tuner group twice and requires the four rows (English, the catalog's --lang 0),
then taps the first row and requires the tuner.
"""
import argparse
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SIMS = ('build/host/waveod-sim', 'build/host-lite/waveod-sim', 'build/host-full/waveod-sim')

# GLOBAL opens the settings; the Tuner group is the second row of the list; its page's first row is Open the tuner
SETTINGS_TAPS = ['wait:3000', 'press:GLOBAL', 'wait:400', 'tap:240,114', 'wait:250', 'tap:240,114', 'wait:500']
PAGE_ROWS = ('Open the tuner', 'A4 reference', 'Sound while tuning', 'Tuner view')
TUNER_LINE = 'A = 440 Hz'


def sim_path(asked):
    if asked:
        return asked
    for rel in SIMS:
        path = os.path.join(ROOT, rel)
        if os.path.exists(path):
            return path
    sys.exit('waveod-sim not found; build it (cmake --preset host && cmake --build --preset host) or pass --sim')


def labels(sim, fw, *commands):
    r = subprocess.run([sim, '--fw', fw, '--lang', '0', *commands, 'ui'], capture_output=True, text=True)
    if r.returncode != 0:
        sys.exit('waveod-sim failed:\n' + r.stderr.strip())
    return [line[len('label: '):] for line in r.stdout.splitlines() if line.startswith('label: ')]


def has(texts, needle):
    return any(needle in text for text in texts)


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--sim', default=None, help='waveod-sim (default: build/host, then host-lite, then host-full)')
    ap.add_argument('--fw', default=os.path.join(ROOT, 'blobs', 'QME-200_FW_USB_V1.2.2.bin'))
    a = ap.parse_args()

    sim = sim_path(a.sim)
    if not os.path.exists(a.fw):
        sys.exit('firmware image not found: ' + a.fw)

    page = labels(sim, a.fw, *SETTINGS_TAPS)
    missing = [row for row in PAGE_ROWS if not has(page, row)]
    if missing or has(page, TUNER_LINE):
        print('the Tuner group did not open its page (expected: ' + ', '.join(PAGE_ROWS) + ')')
        print('labels on the screen: ' + (' | '.join(page) if page else '(none)'))
        return 1

    tuner = labels(sim, a.fw, *SETTINGS_TAPS, 'tap:240,64', 'wait:500')
    if not has(tuner, TUNER_LINE) or has(tuner, 'Tuner view'):
        print('the first row of the page did not open the tuner')
        print('labels on the screen: ' + (' | '.join(tuner) if tuner else '(none)'))
        return 1

    print('ok: the Tuner group opens its page (' + ', '.join(PAGE_ROWS) + ') and its first row opens the tuner')
    return 0


if __name__ == '__main__':
    sys.exit(main())
