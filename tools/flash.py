#!/usr/bin/env python3
"""Grava o firmware real do waveod no Matribox 2 Pro (QME-200) pelo Linux.

O transporte é o ALSA rawmidi direto (``hw:3,0,0``), sem o sequenciador e sem python-rtmidi; foi ele que
gravou os 25.264 pacotes do firmware completo. O updater é o ``qmeupdate`` (o mesmo protocolo do editor
oficial). Este arquivo é só a porta de entrada: sem firmware explícito, usa ``out/QME-200_waveod.bin``.

    python3 tools/flash.py ports
    python3 tools/flash.py probe
    python3 tools/flash.py check
    python3 tools/flash.py flash --yes
    python3 tools/flash.py flash --jump --yes          # pedal no app: reinicia no bootloader e grava
    python3 tools/flash.py flash --force --yes         # já no bootloader e o probe não o reconhece
"""
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'studio'))

from waveod_studio.usb.qmeupdate import main      # noqa: E402

DEFAULT_FW = os.path.join(ROOT, 'out', 'QME-200_waveod.bin')


def _with_default(argv):
    """``check`` e ``flash`` aceitam o firmware como primeiro argumento; sem ele, usa o firmware real."""
    if argv and argv[0] in ('check', 'flash'):
        rest = argv[1:]
        if not rest or rest[0].startswith('-'):
            if not os.path.exists(DEFAULT_FW):
                raise SystemExit('firmware não encontrado: %s\nGere com: python3 tools/run_linux.py package'
                                 % DEFAULT_FW)
            return [argv[0], DEFAULT_FW] + rest
    return argv


if __name__ == '__main__':
    sys.argv = [sys.argv[0]] + _with_default(sys.argv[1:])
    sys.exit(main() or 0)
