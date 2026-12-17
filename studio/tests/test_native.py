"""The original firmware's preset files (waveod_studio/native.py): reading a .prst, the record it gives, waveod's
preset made of it and what each block becomes on a pedal.

    python tests/test_native.py                          a preset written here, read back, and damaged and hostile
                                                         files refused (fast)
    python tests/test_native.py --files DIR              also every .prst in DIR (the original editor's exports)
    python tests/test_native.py --emu WAVEOD.bin         also against the firmware: the pedal's own import of the
                                                         same blocks (editor protocol 0x10000002) and the Studio's
                                                         conversion stored with put() must read back the same
"""
import argparse
import base64
import glob
import json
import os
import random
import struct
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
WAVEOD = os.path.join(HERE, '..', '..')
sys.path.insert(0, os.path.join(HERE, '..'))

from waveod_studio import native as N              # noqa: E402
from waveod_studio import wvpreset as WP           # noqa: E402

failed = 0


def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what))
    failed += not cond


def sample_record():
    """a record as the original stores one: a chain of four blocks (one off the chain), a quick knob, EXP and CTRL"""
    rec = bytearray(N.RECORD_SIZE)
    struct.pack_into('<HHHH', rec, 0, 0x5AA5, 1, 0xFFFF, N.RECORD_SIZE)
    rec[0x0a:0x0a + 17] = b'Lead Solo\0\0\0\0\0\0\0\0'
    rec[0x1e], rec[0x1f] = 63, (-10) & 0xff
    struct.pack_into('<H', rec, 0x20, 132)
    rec[0x22:0x2e] = bytes((3, 0, 7, 0xff)) + b'\xff' * 8
    for s in range(N.SLOTS):
        rec[0x30 + 0x44 * s + 1:0x30 + 0x44 * s + 4] = b'\xff\xff\xff'
    blocks = {0: (1, 3, 0x03000004), 3: (1, 0, 0x0000001b), 7: (0, 11, 0x0F000005), 9: (1, 10, 0x0C000015)}
    for s, (on, menu, id_) in blocks.items():
        d = 0x30 + 0x44 * s
        rec[d], rec[d + 1] = on, menu
        struct.pack_into('<hI15f', rec, d + 2, 0, id_, *[s * 10 + k + 0.5 for k in range(15)])
    rec[0x360:0x366] = bytes((0, 3, 13, 2, 1, 0))
    rec[0x366], rec[0x367] = 1, 1
    struct.pack_into('<bb2xff', rec, 0x368, 0, 1, 10.0, 90.0)
    for j in range(1, 9):
        struct.pack_into('<bb2xff', rec, 0x368 + 12 * j, -1, 0, 0.0, 100.0)
    rec[0x3d4 + 0x18 * 1 + 0] = 1                   # CTRL 2: slot 0
    rec[0x44d:0x44d + 52] = N.TEMPLATE_FS
    rec[0x44d] = 24                                 # FS A: slot 1 (stomp mode)
    rec[0x481:0x481 + 10] = b'ROCK\0\0\0\0\0\0'
    return rec


def test_round_trip():
    rec = sample_record()
    text = N.write_prst(rec)
    check(N.is_native(text) and N.is_native('x/y.PRST') and not N.is_native(b'WP\x01\x00'), 'is_native')
    got = N.read_record(text)
    f = N.record_fields(got)
    check(f['name'] == 'Lead Solo' and f['style'] == 'ROCK', 'name and style: %r %r' % (f['name'], f['style']))
    check((f['volume'], f['pan'], f['bpm']) == (63, -10, 132), 'volume, pan, BPM')
    check(f['order'] == [3, 0, 7], 'chain order: %s' % f['order'])
    check([s['slot'] for s in f['slots']] == [0, 3, 7, 9], 'slots used')
    check(all(s['knobs'] == [s['slot'] * 10 + k + 0.5 for k in range(15)] for s in f['slots']), 'knobs')
    # every field the file carries comes back where the original keeps it
    same = [(0x0a, 17), (0x1e, 1), (0x1f, 1), (0x20, 2), (0x22, 12), (0x360, 8), (0x368, 108), (0x44d, 52),
            (0x481, 10)] + [(0x30 + 0x44 * s, 2) for s in range(12)] + [(0x34 + 0x44 * s, 64) for s in range(12)] + \
        [(0x3d4 + 0x18 * c, 12) for c in range(5)]
    bad = [hex(at) for at, n in same if got[at:at + n] != rec[at:at + n]]
    check(not bad, 'record fields as stored: %s' % (bad or 'all'))
    check(N.body_of(got) == N.body_of(rec), 'written again: the same blocks')

    p = N.to_preset(got, lambda menu, id_: 7 if menu == 3 else -1)
    q = WP.Preset.decode(p.encode())
    m = q.main()
    check(q.name == 'Lead Solo' and q.style == 'ROCK' and m['volume'] == 63 and m['pan'] == -10 and m['bpm'] == 132
          and m['fx_loop'] == 1 and m['exp_group'] == 1, 'waveod preset: main')
    check([s.slot for s in q.chain()] == [3, 0, 7], 'waveod preset: chain')
    by = {s.slot: s for s in q.slots()}
    check(by[0].index == 7 and by[3].index == 0 and by[7].id == 0x0F000005 and by[9].on == 1 and by[7].on == 0,
          'waveod preset: slots (index from the catalog, on / off, ids)')
    check(by[9].knobs == [90.5 + k for k in range(15)], 'waveod preset: knobs')
    check(q.chunk(WP.QK) == bytes((0, 3, 13, 2, 1, 0)), 'waveod preset: quick knobs')
    exp = q.chunk(WP.EXP)
    check(len(exp) == 90 and struct.unpack_from('<bbff', exp) == (0, 1, 10.0, 90.0), 'waveod preset: EXP')
    check(q.chunk(WP.CTRL)[12] == 1 and len(q.chunk(WP.CTRL)) == 60, 'waveod preset: CTRL members')
    check(q.chunk(WP.ROUTE)[:16] == bytes((0, 0, 1, 4, 1, 0xff, 0xff, 0, 0xff, 0xff, 0xff, 2, 0xff, 0xff, 0xff, 0xff)),
          'waveod preset: the chain in series, a cell per position')
    check(q.chunk(WP.FS)[0] == 24 and len(q.chunk(WP.FS)) == 52, 'waveod preset: footswitch functions')

    for bad_text, what in ((b'hello', 'not base64 JSON'), (b'WzEsMiwzXQ==', 'not a preset ([1,2,3])')):
        try:
            N.read_record(bad_text)
            check(False, 'refused: ' + what)
        except N.NativeError:
            check(True, 'refused: ' + what)


def refused(data, what, limit=2.0):
    """data read as a .prst: NativeError (no other exception) within `limit` seconds"""
    t = time.perf_counter()
    try:
        N.read_record(data)
        ok, how = False, 'read'
    except N.NativeError as e:
        ok, how = True, str(e)
    except Exception as e:                          # noqa: BLE001 - the point: nothing else gets out
        ok, how = False, '%s: %s' % (type(e).__name__, e)
    dt = time.perf_counter() - t
    check(ok and dt < limit, 'hostile: %s refused in %.2f s (%s)' % (what, dt, how[:60]))


def test_hostile():
    """a malformed or hostile .prst: a clear error (NativeError) quickly, never another exception or a hang"""
    from waveod_studio.usb.htmidi import lzo1x_decompress, lzo1x_store
    wrap = lambda raw: base64.b64encode(json.dumps(list(raw)).encode())       # noqa: E731
    refused(base64.b64encode(b'1000000000'), 'a number (would be that many zero bytes)')
    refused(base64.b64encode(b'1' * 5000), 'a number past int()\'s digits')
    refused(base64.b64encode(b'[' * 100000), 'nested lists')
    refused(base64.b64encode(b'[1.5, "a"]'), 'not byte values')
    refused(b'Wz' + b'A' * (N.MAX_FILE + 10), 'a file over MAX_FILE')
    # a match before the start of the data: once read as the data's end (Python's negative index)
    refused(wrap(bytes([27]) + b'0123456789' + bytes([0x40, 2])), 'an LZO match from before the start')
    try:
        lzo1x_decompress(lzo1x_store(bytes(1000)), limit=100)
        check(False, 'hostile: an LZO stream over the limit')
    except ValueError:
        check(True, 'hostile: an LZO stream over the limit')
    # a block of the preset port shorter than its header (n < 4)
    body = struct.pack('<III', N.CMD_PRESET_PORT, 2, 0x01040000) + bytes(4)
    refused(wrap(lzo1x_store(body)), 'a block shorter than its header')
    big = N.MAX_FILE + 1
    with tempfile.TemporaryDirectory() as tmp:
        path = os.path.join(tmp, 'big.prst')
        with open(path, 'wb') as fh:
            fh.write(b'W' * big)
        try:
            N.load(path)
            check(False, 'hostile: load() of a file over MAX_FILE')
        except N.NativeError:
            check(True, 'hostile: load() of a file over MAX_FILE')

    # a valid file, damaged at random (its LZO bytes, then its text): NativeError or a record that converts
    rnd = random.Random(1234)
    raw = bytes(json.loads(base64.b64decode(N.write_prst(sample_record()))))
    text = N.write_prst(sample_record())
    worst, bad, n, start = 0.0, [], 0, time.perf_counter()
    while n < 3000 and time.perf_counter() - start < 30:
        n += 1
        if n % 2:
            b = bytearray(raw)
            for _ in range(rnd.randint(1, 8)):
                b[rnd.randrange(len(b))] = rnd.randrange(256)
            data = wrap(b)
        else:
            b = bytearray(text)
            for _ in range(rnd.randint(1, 4)):
                b[rnd.randrange(len(b))] = rnd.choice(b'AZaz09+/=[]{},"')
            data = bytes(b)
        t = time.perf_counter()
        try:
            rec = N.read_record(data)
            N.to_preset(rec, lambda menu, id_: 70000).encode()   # an index out of 'h' too
            N.survey(N.record_fields(rec), {})
        except N.NativeError:
            pass
        except Exception as e:                      # noqa: BLE001
            bad.append('%s: %s' % (type(e).__name__, e))
        worst = max(worst, time.perf_counter() - t)
    check(not bad and worst < 1.0, 'hostile: %d damaged files, only NativeError, slowest %.3f s%s'
          % (n, worst, (' (%s)' % bad[:3]) if bad else ''))


def test_survey():
    cats = {
        0: [dict(index=0, id=0x1b, name='NR', kind='firmware', type='')],
        3: [dict(index=0, id=0x03000000, name='Drive A', kind='firmware', type=''),
            dict(index=1, id=0x03000004, name='Drive B', kind='firmware', type='')],
        5: [dict(index=0, id=0x0A000001, name='Cab 1', kind='firmware', type='')],
        7: [dict(index=0, id=0x01000035, name='EQ 5', kind='firmware', type='')],
        8: [dict(index=0, id=0x04000001, name='Chorus', kind='firmware', type='')],
        10: [], 11: [dict(index=5, id=0x0F000005, name='CLONE 6', kind='clone', type='')],
    }
    r = N.resolve
    check(r(cats, 3, 0x03000004)[0] == 'exact' and r(cats, 3, 0x03000004)[2]['index'] == 1, 'resolve: exact')
    check(r(cats, 4, 0x0A000001)[:2] == ('exact', 5), 'resolve: the next menu, as the pedal looks')
    check(r(cats, 8, 0x04000099)[0] == 'replaced' and r(cats, 8, 0x04000099)[2]['name'] == 'Chorus',
          'resolve: unknown effect, the menu\'s first one')
    check(r(cats, 8, 0x57080999)[0] == 'missing', 'resolve: a waveod effect not installed')
    check(r(cats, 7, 0x01000071)[0] == 'routing', 'resolve: the original\'s Path B')
    check(r(cats, 10, 0x0C000015)[0] == 'dropped', 'resolve: nothing in the menu')
    f = N.record_fields(sample_record())
    s = N.survey(f, cats)
    check([b['slot'] for b in s] == [3, 0, 7, 9] and [b['position'] for b in s] == [0, 1, 2, -1],
          'survey: chain order, then the blocks off it')
    check([b['status'] for b in s] == ['exact', 'exact', 'exact', 'dropped'] and s[2]['note'] == 'clone' and
          s[1]['name'] == 'Drive B' and s[1]['menu'] == 'DRV', 'survey: %s' % [(b['menu'], b['status']) for b in s])
    check(N.menus_of(f) == [0, 1, 3, 4, 10, 11, 12], 'menus_of: %s' % N.menus_of(f))
    look = N.index_lookup(cats)
    check(look(3, 0x03000004) == 1 and look(8, 0x04000099) == 0, 'index_lookup')


def test_files(folder):
    files = sorted(glob.glob(os.path.join(folder, '*.prst')))
    check(bool(files), 'files: %d .prst in %s' % (len(files), folder))
    for path in files:
        with open(path, 'rb') as fh:
            data = fh.read()
        name = os.path.basename(path)
        try:
            rec = N.read_record(data)
        except N.NativeError as e:
            check(False, '%s: %s' % (name, e))
            continue
        f = N.record_fields(rec)
        # the blocks written again are the file's but for the bytes the original leaves unset (version, author,
        # info: 0x0101 +0x0C..0x0F and +0x24..0x66; CTRL +0x0C..0x10)
        body, mine = N.unwrap(data), N.body_of(rec)
        loose = set()
        at = 0
        while at + 12 <= len(body):
            n, sub = struct.unpack_from('<II', body, at + 4)
            if sub == 0x01010000:
                loose.update(range(at + 0x0c, at + 0x10), range(at + 0x24, at + 0x67))
            elif sub == 0x01080000:
                loose.update(range(at + 0x0c, at + 0x11))
            at += 8 + n
        diff = [i for i in range(min(len(body), len(mine))) if body[i] != mine[i] and i not in loose]
        slots = {s['slot'] for s in f['slots']}
        check(len(body) == len(mine) and not diff and f['name'] and all(o in slots for o in f['order']),
              '%s: "%s", %d blocks, written again the same%s' % (name, f['name'], len(f['order']),
                                                                 ' (differs at %s)' % diff[:4] if diff else ''))


def test_web(tmp):
    """the Studio's calls (webapp.Api) the page makes for a .prst, the file dialog answered by the test"""
    from waveod_studio import webapp

    class Pedal:
        name = 'fake'
        cats = {0: [dict(index=0, id=0x1b, name='NR', kind='firmware', type='')],
                3: [dict(index=0, id=0x03000000, name='Drive A', kind='firmware', type=''),
                    dict(index=1, id=0x03000004, name='Drive B', kind='firmware', type='')],
                11: [dict(index=5, id=0x0F000005, name='CLONE 6', kind='clone', type='')],
                10: [dict(index=0, id=0x0C000001, name='Room', kind='firmware', type='')]}
        stored = {}

        def catalog(self, menu):
            return self.cats.get(menu, [])

        def put(self, index, data):
            self.stored[index] = data

        def close(self):
            pass

    path = os.path.join(tmp, 'Lead Solo.prst')
    with open(path, 'wb') as fh:
        fh.write(N.write_prst(sample_record()))
    webapp.Api._watch = lambda self: None
    api = webapp.Api()
    api._pedal = pedal = Pedal()
    api._ask_path = lambda save, types, kind, name='', many=False: path
    f = api.pick_preset()
    check(f['native'] and not f['pack'] and f['name'] == 'Lead Solo' and f['blocks'] == 3,
          'web pick: an original preset (%s)' % {k: f[k] for k in ('name', 'blocks', 'native')})
    st = [(b['menu'], b['status'], b['name']) for b in f['blocks_report']]
    check(st == [('DYN', 'exact', 'NR'), ('DRV', 'exact', 'Drive B'), ('CLN', 'exact', 'CLONE 6'),
                 ('RVB', 'replaced', 'Room')], 'web pick: the blocks (%s)' % st)
    check(any('*.prst' in t for t in webapp.file_types('import_')), 'web: the import dialog offers .prst')
    api.import_preset(17, path)
    q = WP.Preset.decode(pedal.stored[17])
    check(q.name == 'Lead Solo' and [s.slot for s in q.chain()] == [3, 0, 7] and
          {s.slot: s.index for s in q.slots()}[0] == 1, 'web import: stored as waveod\'s preset')


def test_emulator(fw):
    sys.path.insert(0, os.path.join(WAVEOD, 'tools'))
    sys.path.insert(0, HERE)
    import check_editor as ce
    from waveod_studio import protocol as P
    from waveod_studio.usb import htmidi
    from waveod_studio.emulated import firmware_elf
    from test_emulator import EmuTransport
    ce.htmidi = htmidi
    print('     emulated pedal (a few minutes)...')
    w = ce.Waveod(fw, firmware_elf(fw))
    p = P.Pedal(transport=EmuTransport(w), timeout=60)
    cats = {m: p.catalog(m) for m in range(16)}
    rec = sample_record()
    # one effect of each kind the pedal has: the sample's ids are made up
    for s, menu in ((0, 3), (3, 0), (9, 10)):
        struct.pack_into('<I', rec, 0x30 + 0x44 * s + 4, cats[menu][-1]['id'])
    text = N.write_prst(rec)
    # the original editor's import: the same blocks to the pedal (FUN_0002E110 / preset_msgs.c import_preset)
    body = N.unwrap(text)
    htmidi.transact(p.port, N.CMD_PRESET_PORT, struct.pack('<I', 200) + body, flag=htmidi.FLAG_DATA,
                    want=0x17000000, timeout=60, gap=0.0, log=lambda *a: None)
    # the Studio's: the record made into waveod's format and stored with put()
    p.put(201, N.to_preset(N.read_record(text), N.index_lookup(cats)).encode())
    a, b = WP.Preset.decode(p.get(200)[1]), WP.Preset.decode(p.get(201)[1])
    check(a.name == b.name == 'Lead Solo', 'emu: the names (%r, %r)' % (a.name, b.name))
    check(a.main() == b.main(), 'emu: main (%s / %s)' % (a.main(), b.main()))
    sa = [(s.slot, s.on, s.menu, s.index, s.id, s.knobs) for s in a.slots()]
    sb = [(s.slot, s.on, s.menu, s.index, s.id, s.knobs) for s in b.slots()]
    check(sa == sb, 'emu: the slots, as the pedal stored them (%d)' % len(sa))
    for tag, what in ((WP.QK, 'quick knobs'), (WP.EXP, 'EXP'), (WP.CTRL, 'CTRL'), (WP.FS, 'footswitches'),
                      (WP.CONTROLS, 'control table'), (WP.ROUTE, 'routing')):
        check(a.chunk(tag) == b.chunk(tag), 'emu: %s the same' % what)
    ta, tb = p.describe(200)[0], p.describe(201)[0]
    check(ta.encode() == tb.encode(), 'emu: the control tables the pedal plays')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--files', help='a folder of .prst files of the original editor')
    ap.add_argument('--emu', help='waveod firmware (.bin) for the emulator cases')
    a = ap.parse_args()
    test_round_trip()
    test_hostile()
    test_survey()
    with tempfile.TemporaryDirectory() as tmp:
        test_web(tmp)
    if a.files:
        test_files(a.files)
    if a.emu:
        test_emulator(a.emu)
    print('%d failed' % failed)
    sys.exit(1 if failed else 0)


if __name__ == '__main__':
    main()
