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
from waveod_studio.webapp import preset_view, table_view         # noqa: E402
from waveod_studio import wvpreset, bench as BN, flashmap as FM, pack as PK   # noqa: E402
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
    ('settings', PR.SETTINGS, b'', lambda p: p.settings()),
    ('settings_put', PR.SETTINGS_PUT, struct.pack('<I', 1) + struct.pack('<If', 33, 1.0),
     lambda p: p.set_settings({'tuner_mute': 1})),
    ('eq_profiles', PR.EQ_PROFILES, struct.pack('<II', 0, 0), lambda p: p.eq_profiles()),
    ('meters', PR.METERS, b'', lambda p: p.meters()),
    ('drums', PR.DRUMS, b'', lambda p: p.drums()),
    ('drum_get0', PR.DRUM_GET, struct.pack('<I', 0), lambda p: {'record_b64': b64(p.drum_get(0))}),
    ('get0', PR.GET, struct.pack('<I', 0), lambda p: {'origin': p.get(0)[0], 'data_b64': b64(p.get(0)[1])}),
    ('preset_view0', PR.GET, struct.pack('<I', 0), lambda p: preset_view(0, *p.get(0))),
    ('lib_info', PR.LIB_INFO, b'', lambda p: p.library_info()),
    ('clones', PR.CLONES, b'', lambda p: p.clones()),
    ('ir_names', PR.IR_NAMES, b'', lambda p: p.ir_names()),
    ('describe0', PR.DESCRIBE, struct.pack('<I', 0), lambda p: describe_view(p, 0)),
    ('global_controls', PR.GLOBAL, b'', lambda p: table_view(p.global_controls())),
    ('preset_mods0', PR.GET, struct.pack('<I', 0),
     lambda p: wvpreset.Preset.decode(p.get(0)[1]).mods()),
    ('latency_get', PR.LATENCY_GET, b'', lambda p: p.latency_result()),
    ('profile', BN.PROFILE, struct.pack('<I', 1), lambda p: BN.read_profile(p, True)),
    ('pack_export', 0, b'', lambda p: pack_export_view(p, 0)),
]


def describe_view(p, index=0):
    table, blocks = p.describe(index)
    return dict(table=table_view(table), blocks=[dict(slot=b.slot, menu=b.menu, name=b.name,
        params=[dict(index=q.index, knob=q.knob, name=q.name, min=q.min, max=q.max, step=q.step)
                for q in b.params]) for b in blocks])


def pack_export_view(p, index=0):
    """pack.export of a stored preset, as a pack checked: the manifest (without the creation time) and the files"""
    import tempfile, zipfile
    path = tempfile.mktemp('.wvpack')
    try:
        man = PK.export(p, index, path)
        with zipfile.ZipFile(path) as z:
            names = sorted(z.namelist())
            preset = z.read(PK.PRESET_FILE)
    finally:
        try:
            os.remove(path)
        except OSError:
            pass
    return dict(manifest={k: v for k, v in man.items() if k != 'created'}, names=names, preset_b64=b64(preset))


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
        if name != 'pack_export':                     # the export makes its own series of requests
            p.request(cmd, payload)
            sent, got = list(rec.sent), list(rec.received)
        else:
            decoded = decode(p)
            sent, got = list(rec.sent), list(rec.received)
        if name == 'presets' and got:
            msg = sysex_message(got)
            n, = struct.unpack_from('<I', msg, 4)
            body = msg[8:8 + n]
            lzo = {'compressed_b64': b64(body), 'plain_b64': b64(htmidi.lzo1x_decompress(body))}
        if name != 'pack_export':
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
