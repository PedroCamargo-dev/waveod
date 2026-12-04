"""fwports as an app that needs no Python (tools/package_studio.py puts it in waveod Studio's download, an app of its
own beside the Studio's): the window, or with arguments the command line (`fwports list FIRMWARE.bin`, ...).
`python -m fwports` is the same from the sources (docs/fwports.md)."""
import sys

from fwports.__main__ import main

if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
