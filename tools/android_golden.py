"""Golden protocol fixtures for the Android app's Kotlin port.

    python tools/android_golden.py out/QME-200_waveod.bin --out android/core/src/test/resources/golden

Boots the firmware in the ARM emulator (tools/emu.py through check_editor's USB host), records, for a few
editor requests, every SysEx packet sent and received, and the decoded answer of the Python backend. The
Kotlin tests replay the packets through the ported transport/protocol and compare the JSON.

It also writes one real compressed response body and its decompressed bytes, so the Kotlin LZO port is
tested against the pedal's own stream (the current firmware writes literal runs; the codec's
back-reference paths get a synthetic vector in LzoTest).
"""
import argparse
import base64
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(ROOT, 'studio'))
sys.path.insert(0, os.path.join(ROOT, 'studio', 'tests'))
sys.path.insert(0, os.path.join(ROOT, 'tools'))

import check_editor as ce                                     # noqa: E402
from test_emulator import EmuTransport                         # noqa: E402
from waveod_studio import protocol as PR                       # noqa: E402
from waveod_studio.usb import htmidi                           # noqa: E402

ce.htmidi = htmidi


class RecordingTransport:
    """EmuTransport with every packet kept, for the fixtures"""

    def __init__(self, inner):
        self.inner = inner
        self.sent = []
        self.received = []

    def send(self, sysex):
        self.sent.append(bytes(sysex))
        self.inner.send(sysex)

    def receive(self):
        out = self.inner.receive()
        self.received.extend(bytes(p) for p in out)
        return out

    def wait(self, seconds):
        self.inner.wait(seconds)

    def close(self):
        pass


CASES = [
    ('info', PR.INFO, b'', lambda p: p.info()),
    ('presets', PR.LIST, b'', lambda p: p.presets()),
    ('rig', PR.RIG, b'', lambda p: p.rig()),
    ('block0', PR.BLOCK, struct.pack('<I', 0), lambda p: p.block(0)),
    ('catalog_drv', PR.CATALOG, struct.pack('<II', 3, 0), lambda p: p.catalog(3)),
    ('edit_param', PR.EDIT, struct.pack('<IiiIf', 0, 0, 0, 0, 12.0), lambda p: p.edit(0, 0, 0, 0, 12.0)),
]


def sysex_message(packets):
    """the protocol message carried by a list of SysEx packets (nibbles back to bytes)"""
    out = bytearray()
    total = None
    for p in packets:
        if len(p) < 14 or p[0] != 0xF0 or p[-1] != 0xF7 or p[3:5] != b'MP':
            continue
        total = p[9] | p[10] << 7
        nib = p[13:-1]
        out += bytes(nib[i] << 4 | nib[i + 1] for i in range(0, len(nib) - 1, 2))
        if len(out) >= total:
            break
    if total is None:
        raise RuntimeError('no SysEx message in the recorded packets')
    return bytes(out[:total])


def b64(data):
    return base64.b64encode(bytes(data)).decode('ascii')


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('fw', help='the firmware .bin')
    ap.add_argument('--elf', help='the ELF beside it (default: FW.elf, else build/fw/waveod.elf)')
    ap.add_argument('--out', default=os.path.join(ROOT, 'android', 'core', 'src', 'test', 'resources', 'golden'))
    a = ap.parse_args()

    elf = a.elf or os.path.splitext(a.fw)[0] + '.elf'
    if not os.path.exists(elf):
        alt = os.path.join(ROOT, 'build', 'fw', 'waveod.elf')
        elf = alt if os.path.exists(alt) else elf
    if not os.path.exists(elf):
        sys.exit('ELF não encontrado: passe --elf (o emulador precisa dos símbolos)')
    print('emulando %s com %s' % (a.fw, elf), flush=True)

    try:
        w = ce.Waveod(a.fw, elf)
    except Exception as e:                                    # noqa: BLE001 - the user needs the reason
        sys.exit('o emulador não subiu: %s' % (e,))

    rec = RecordingTransport(EmuTransport(w))
    p = PR.Pedal(transport=rec, timeout=60)
    cases, lzo = {}, None

    for name, cmd, payload, decode in CASES:
        rec.sent.clear()
        rec.received.clear()
        p.request(cmd, payload)
        sent, got = list(rec.sent), list(rec.received)
        if name == 'presets' and got:
            msg = sysex_message(got)
            n, = struct.unpack_from('<I', msg, 4)
            body = msg[8:8 + n]
            lzo = {'compressed_b64': b64(body), 'plain_b64': b64(htmidi.lzo1x_decompress(body))}
        decoded = decode(p)
        cases[name] = {
            'cmd': cmd,
            'payload_b64': b64(payload),
            'request_packets_b64': [b64(x) for x in sent],
            'packets_b64': [b64(x) for x in got],
            'decoded': decoded,
        }
        print('%-12s %d req, %d resp' % (name, len(sent), len(got)), flush=True)

    if lzo is None:
        sys.exit('a resposta de LIST veio vazia: sem vetor de LZO real')
    out = {
        'protocol': cases['info']['decoded']['protocol'],
        'cases': cases,
        'lzo': lzo,
    }
    os.makedirs(a.out, exist_ok=True)
    path = os.path.join(a.out, 'golden.json')
    with open(path, 'w', encoding='utf-8') as f:
        json.dump(out, f, ensure_ascii=False, separators=(',', ':'))
    print('%s (%d bytes), %d casos, LZO real %d -> %d bytes'
          % (path, os.path.getsize(path), len(cases),
             len(base64.b64decode(lzo['compressed_b64'])), len(base64.b64decode(lzo['plain_b64']))))


if __name__ == '__main__':
    main()
