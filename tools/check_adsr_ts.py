"""waveod Studio's ADSR (studio/ui/src/lib/adsr.ts) against the pedal's engine (src/engine/modulators.c).

    python tools/check_adsr_ts.py [--cc CC]

tests/adsr_ref.c runs the engine's ADSR on scripted triggers (held, curves, ONE SHOT, retriggered in the release
from where it is and from 0, LATCH, a tap in HOLD, 0 ms stages, a press and release in one block) and prints every
block's value; tests/adsr_ts.mjs runs the same scripts through lib/adsr.ts under Node and compares. The engine's
exp2 is a fast approximation (sdk/wvfx.h), so a bent stage may differ by ~1e-4: the limit is 5e-4.
CC: the host C compiler (default: the one build/host was configured with, else `cc`); Node 22.6 or later.
"""
import argparse
import os
import re
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def host_cc():
    cache = os.path.join(ROOT, 'build', 'host', 'CMakeCache.txt')
    if os.path.exists(cache):
        text = open(cache, encoding='utf-8', errors='replace').read()
        for name in ('WAVEOD_HOST_CC', 'CMAKE_C_COMPILER'):
            m = re.search(r'^%s:\w+=(.+)$' % name, text, re.M)
            if m and os.path.exists(m.group(1).strip()):
                return m.group(1).strip()
    return 'cc'


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--cc', default=None)
    a = ap.parse_args()
    cc = a.cc or host_cc()
    with tempfile.TemporaryDirectory() as tmp:
        exe = os.path.join(tmp, 'adsr_ref.exe' if os.name == 'nt' else 'adsr_ref')
        inc = ['-I' + os.path.join(ROOT, d) for d in ('src', 'config', os.path.join('third_party', 'lvgl'))]
        subprocess.run([cc, '-O2', '-std=gnu11', '-ffp-contract=off', '-DWAVEOD_HOST', '-D_USE_MATH_DEFINES', *inc,
                        '-o', exe, os.path.join(ROOT, 'tests', 'adsr_ref.c')], check=True,
                       shell=cc.lower().endswith(('.cmd', '.bat')))
        ref = os.path.join(tmp, 'ref.json')
        with open(ref, 'wb') as f:
            f.write(subprocess.run([exe], check=True, capture_output=True).stdout)
        r = subprocess.run(['node', os.path.join(ROOT, 'tests', 'adsr_ts.mjs'),
                            os.path.join(ROOT, 'studio', 'ui', 'src', 'lib', 'adsr.ts'), ref])
        return r.returncode


if __name__ == '__main__':
    sys.exit(main())
