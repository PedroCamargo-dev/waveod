"""waveod Studio as a Windows app (tools/package_studio.py): the interface in its own window, no console, no
Python needed on the machine. `python -m waveod_studio --web` is the same app from the sources.

`waveod-studio --fwports [ARGS]` is fwports (docs/fwports.md), which comes with the app: the Effects screen opens
it this way, in a process of its own; with ARGS it is fwports' command line (`python -m fwports ARGS`)."""
import sys

if __name__ == '__main__':
    if sys.argv[1:2] == ['--fwports']:
        from fwports.__main__ import main as fwports
        sys.exit(fwports(sys.argv[2:]))
    from waveod_studio import webapp
    sys.exit(webapp.main(sys.argv[1:]))
