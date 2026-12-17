"""The original firmware's preset files (.prst, the original editor's Export): read, turned into waveod's format.

A .prst file is text: base64 of a JSON array of byte values. The bytes are an LZO1X stream (usb/htmidi.py), and
what it holds is the body of the editor protocol's preset message 0x10000002 without its first word (the preset's
place): nine blocks {u32 cmd 0x10000002, u32 length, u32 sub-address, ...}, the same blocks the pedal sends for an
export and reads for an import (waveod/src/editor/preset_msgs.c, the original's FUN_0002E110):

    0x0100 the sizes (4, 3, 12, 1, 5, 1, 15)       0x0101 version, name[17] (+3), author / info, style[10]
    0x0102 quick knobs: target[3], parameter[3]     0x0103 footswitches: press[4], hold[4], 3 more functions
    0x0104 chain: order[12], menu[12], id[12]       0x0105 knobs[12][15], on[12], u16 volume, u16 BPM, pan, FX loop
    0x0107 EXP: group, slot[9], parameter[9], min[9], max[9]
    0x0108 CTRL: 5 unset bytes, member[5][12]       0x0109 version words

read_record() puts them in the original's stored record (fw/preset_format.h, 0x48C bytes) the way the pedal's
import does, starting from the original's template; to_preset() makes waveod's preset of it (fw/wv_preset.c's
chunks, the way wvp_encode writes a preset decoded from such a record); survey() says, against the catalogs of
the pedal it goes to, what each block becomes there.
"""
import base64
import json
import struct

from waveod_studio import wvpreset as WP
from waveod_studio.i18n import tr
from waveod_studio.usb.htmidi import lzo1x_decompress

EXT = '.prst'
# a file of the original editor is a few KB (blocks of about 1.2 KB, written as JSON numbers in base64); these are
# far above it and keep a hostile file from taking the memory or the time
MAX_FILE = 256 * 1024
MAX_BODY = 64 * 1024
CMD_PRESET_PORT = 0x10000002
RECORD_SIZE = 0x48C
SLOTS, KNOBS = 12, 15
MENU_TAGS = ('DYN', 'FX', 'WAH', 'DRV', 'AMP', 'CAB', 'IR', 'EQ', 'MOD', 'DLY', 'RVB', 'CLN', 'LOOP', 'SND', 'RTN',
             'VOL')
MENU_IR, MENU_EQ, MENU_CLONE = 6, 7, 11
CLONE_ID0 = 0x0F000000                              # Clone slot n is 0x0F000000 + n (fw/catalog.h)

# the original's template record (fw/preset_default.c): the parts an import does not set all come from it, and of
# those waveod's preset keeps only the footswitch functions (+0x44D, 2 x 26)
TEMPLATE_FS = bytes.fromhex('01000200030004000a00090000000000000000000700051700000d0d0e0e0f0f10100a0a09090000000000'
                            '000000070005170000')


class NativeError(ValueError):
    pass


def is_native(path_or_data):
    """a .prst file by its name, or bytes that look like one (base64 of '[')"""
    if isinstance(path_or_data, str):
        return path_or_data.lower().endswith(EXT)
    return bytes(path_or_data[:4]).lstrip().startswith(b'Wz')


def load(path):
    """a .prst file's text, refused (NativeError) past MAX_FILE before it is read whole"""
    with open(path, 'rb') as f:
        data = f.read(MAX_FILE + 1)
    if len(data) > MAX_FILE:
        raise NativeError(tr('py.native_too_big', kb=MAX_FILE // 1024))
    return data


def unwrap(data):
    """the decompressed blocks of a .prst file's text; anything else raises NativeError"""
    if len(data) > MAX_FILE:
        raise NativeError(tr('py.native_too_big', kb=MAX_FILE // 1024))
    try:
        values = json.loads(base64.b64decode(bytes(data).strip(), validate=False))
        if not isinstance(values, list):            # bytes(n) of a number would be n zeros
            raise ValueError('not a list of bytes')
        raw = bytes(values)
    except (ValueError, TypeError, OverflowError, RecursionError) as e:    # RecursionError: [[[[...
        raise NativeError(tr('py.native_not_prst', error=e)) from None
    try:
        body = lzo1x_decompress(raw, MAX_BODY)
    except Exception as e:                          # a damaged stream: IndexError, ValueError...
        raise NativeError(tr('py.native_damaged', error=e)) from None
    if len(body) < 12 or struct.unpack_from('<I', body)[0] != CMD_PRESET_PORT:
        raise NativeError(tr('py.native_no_blocks'))
    return body


def blocks(body):
    """{sub-address >> 16: the block's bytes from its cmd on} of the decompressed blocks (each at least 12 bytes)"""
    out, at = {}, 0
    while at + 12 <= len(body):
        cmd, n, sub = struct.unpack_from('<III', body, at)
        if cmd != CMD_PRESET_PORT or n < 4 or at + 8 + n > len(body):
            break
        if sub & 0xffff == 0:
            out[sub >> 16] = body[at:at + 8 + n]
        at += 8 + n
    return out


def read_record(data):
    """the original's stored record (bytearray, 0x48C) of a .prst file's text, as the pedal's import makes it; the
    parts the file does not carry are zeros but for the footswitch functions (the template's)"""
    b = blocks(unwrap(data))
    if 0x104 not in b or 0x105 not in b:
        raise NativeError(tr('py.native_no_chain'))
    rec = bytearray(RECORD_SIZE)
    struct.pack_into('<HHHH', rec, 0, 0x5AA5, 1, 0xFFFF, RECORD_SIZE)
    rec[0x44d:0x44d + len(TEMPLATE_FS)] = TEMPLATE_FS
    rec[0x360:0x366] = b'\xff\xff\x0d\x00\x00\x00'
    for s in range(SLOTS):                          # empty slots: menu -1, index -1
        rec[0x30 + 0x44 * s + 1:0x30 + 0x44 * s + 4] = b'\xff\xff\xff'
    rec[0x22:0x2e] = b'\xff' * SLOTS

    def need(blk, n):
        if len(blk) < n:
            raise NativeError(tr('py.native_short', block='%#06x' % (struct.unpack_from('<I', blk, 8)[0] >> 16)))
        return blk

    if 0x101 in b:
        x = need(b[0x101], 0x71)
        rec[0x0a:0x0a + 17] = x[0x10:0x10 + 17]
        rec[0x481:0x481 + 10] = x[0x67:0x67 + 10]
    if 0x102 in b:
        rec[0x360:0x366] = need(b[0x102], 0x12)[0x0c:0x12]
    if 0x103 in b:
        x = need(b[0x103], 0x17)
        for k in range(4):
            rec[0x44d + 2 * k] = x[0x0c + k]
            rec[0x44e + 2 * k] = x[0x10 + k]
        rec[0x461:0x464] = x[0x14:0x17]
    x = need(b[0x104], 0x54)
    for s in range(SLOTS):
        d = 0x30 + 0x44 * s
        rec[0x22 + s] = x[0x0c + s]
        rec[d + 1] = x[0x18 + s]
        rec[d + 4:d + 8] = x[0x24 + 4 * s:0x28 + 4 * s]
    x = need(b[0x105], 0x2ee)
    for s in range(SLOTS):
        d = 0x30 + 0x44 * s
        rec[d + 8:d + 8 + 60] = x[0x0c + 60 * s:0x0c + 60 * s + 60]
        rec[d] = x[0x2dc + s]
    rec[0x1e] = x[0x2e8]
    rec[0x20:0x22] = x[0x2ea:0x2ec]
    rec[0x1f] = x[0x2ec]
    rec[0x366] = x[0x2ed]
    if 0x107 in b:
        x = need(b[0x107], 0x67)
        rec[0x367] = x[0x0c]
        for j in range(9):
            e = 0x368 + 12 * j
            rec[e] = x[0x0d + j]
            rec[e + 1] = x[0x16 + j]
            rec[e + 4:e + 8] = x[0x1f + 4 * j:0x23 + 4 * j]
            rec[e + 8:e + 12] = x[0x43 + 4 * j:0x47 + 4 * j]
    if 0x108 in b:
        x = need(b[0x108], 0x4d)
        for c in range(5):
            rec[0x3d4 + 0x18 * c:0x3d4 + 0x18 * c + 12] = x[0x11 + 12 * c:0x11 + 12 * c + 12]
    return rec


def _text(raw):
    """a name field as the pedal reads it (copy_text): up to a zero or 0xFF, trailing spaces dropped"""
    out = bytearray()
    for c in raw:
        if c in (0, 0xff):
            break
        out.append(c)
    return out.decode('latin-1').rstrip(' ')


def _i8(v):
    return v - 256 if v > 127 else v


def record_fields(rec):
    """the record's fields as preset_decode reads them: dict(name, style, volume, pan, bpm, order, slots)"""
    order = []
    for i in range(SLOTS):
        o = _i8(rec[0x22 + i])
        if not 0 <= o < SLOTS or len(order) != i:
            break
        order.append(o)
    slots = []
    for i in range(SLOTS):
        d = 0x30 + 0x44 * i
        menu = _i8(rec[d + 1])
        if menu < 0:
            continue
        slots.append(dict(slot=i, on=rec[d], menu=menu, id=struct.unpack_from('<I', rec, d + 4)[0],
                          knobs=list(struct.unpack_from('<15f', rec, d + 8))))
    return dict(name=_text(rec[0x0a:0x0a + 17]), style=_text(rec[0x481:0x481 + 10]), volume=rec[0x1e],
                pan=_i8(rec[0x1f]), bpm=struct.unpack_from('<H', rec, 0x20)[0], order=order, slots=slots)


def to_preset(rec, index_of=None):
    """waveod's preset (wvpreset.Preset) of the original's record: the chunks wvp_encode writes for a preset
    decoded from it (name, style, main, the used slots, quick knobs, EXP, CTRL members, footswitch functions) and
    the routing: the plain series of the chain, as the pedal lays it out for such a record. index_of(menu, id): the
    slot's index in the receiving pedal's catalog (the pedal finds it again by id when it loads the preset)."""
    f = record_fields(rec)
    p = WP.Preset()
    p.name = f['name']
    p.style = f['style']
    order = bytes((o & 0xff) for o in f['order']) + b'\xff' * (SLOTS - len(f['order']))
    p.set_chunk(WP.MAIN, struct.pack('<BbHBBB', f['volume'], f['pan'], f['bpm'], rec[0x366], rec[0x367],
                                     len(f['order'])) + order)
    for s in f['slots']:
        index = index_of(s['menu'], s['id']) if index_of else 0
        index = max(0, min(int(index), 0x7fff))   # -1 (not found): 0, the pedal looks it up by id
        p.chunks.append((WP.SLOT, struct.pack('<BBbhIB', s['slot'], s['on'], s['menu'], index,
                                              s['id'], KNOBS) + struct.pack('<15f', *s['knobs'])))
    # the routing as the pedal lays it out for such a record (preset_route_default): the series of the chain, each
    # block in the cell of its position
    cells = bytearray(b'\xff' * SLOTS)
    for pos, slot in enumerate(f['order']):
        cells[slot] = pos
    p.set_chunk(WP.ROUTE, bytes((0, 0, 1, 4)) + bytes(cells) + bytes((50, 100, 100, 50, 50, 50)))
    p.set_chunk(WP.QK, bytes(rec[0x360:0x366]))
    exp = bytearray()
    for j in range(9):
        e = 0x368 + 12 * j
        exp += bytes(rec[e:e + 2]) + bytes(rec[e + 4:e + 12])
    p.set_chunk(WP.EXP, exp)
    p.set_chunk(WP.CTRL, b''.join(bytes(rec[0x3d4 + 0x18 * c:0x3d4 + 0x18 * c + 12]) for c in range(5)))
    p.set_chunk(WP.FS, bytes(rec[0x44d:0x44d + 52]))
    return p


def read(data, index_of=None):
    """(waveod's preset, the record's fields) of a .prst file's text"""
    rec = read_record(data)
    return to_preset(rec, index_of), record_fields(rec)


def body_of(rec):
    """the preset message's blocks for a record, as the pedal's export writes them (preset_msgs.c preset_reply),
    without the first word; the bytes the original leaves unset are zeros"""
    def block(sub, payload):
        return struct.pack('<III', CMD_PRESET_PORT, 4 + len(payload), sub) + bytes(payload)

    slot = [bytes(rec[0x30 + 0x44 * s:0x30 + 0x44 * s + 0x44]) for s in range(SLOTS)]
    out = block(0x01000000, bytes((4, 3, 12, 1, 5, 1, 15)))
    out += block(0x01010000, bytes(4) + bytes(rec[0x0a:0x0a + 20]) + bytes(67) + bytes(rec[0x481:0x48b]))
    out += block(0x01020000, rec[0x360:0x366])
    out += block(0x01030000, bytes(rec[0x44d + 2 * k] for k in range(4)) + bytes(rec[0x44e + 2 * k] for k in range(4))
                 + bytes(rec[0x461:0x464]))
    out += block(0x01040000, bytes(rec[0x22:0x2e]) + bytes(s[1] for s in slot) + b''.join(s[4:8] for s in slot))
    out += block(0x01050000, b''.join(s[8:68] for s in slot) + bytes(s[0] for s in slot) +
                 struct.pack('<H', rec[0x1e]) + bytes(rec[0x20:0x22]) + bytes((rec[0x1f], rec[0x366])))
    exp = bytes((rec[0x367],)) + bytes(rec[0x368 + 12 * j] for j in range(9)) + \
        bytes(rec[0x369 + 12 * j] for j in range(9)) + b''.join(bytes(rec[0x36c + 12 * j:0x370 + 12 * j])
                                                               for j in range(9)) + \
        b''.join(bytes(rec[0x370 + 12 * j:0x374 + 12 * j]) for j in range(9))
    out += block(0x01070000, exp)
    out += block(0x01080000, bytes(5) + b''.join(bytes(rec[0x3d4 + 0x18 * c:0x3d4 + 0x18 * c + 12]) for c in range(5)))
    out += block(0x01090000, struct.pack('<II', 0x3f800000, 0x300000C8))
    return out


def write_prst(rec):
    """a .prst file's text for a record, as the original editor writes one (the tests' samples)"""
    from waveod_studio.usb.htmidi import lzo1x_store
    return base64.b64encode(json.dumps(list(lzo1x_store(body_of(rec))), separators=(',', ':')).encode())


# ---------------------------------------------------------------------------------------------- what each block becomes
def resolve(catalogs, menu, id_):
    """what the receiving pedal does with a block (fw/catalog.c catalog_resolve, model/rig.c rig_resolve):
    (status, menu, item or None). catalogs: {menu: [{index, id, kind, name, type}]} (protocol.catalog).
      exact     the pedal has the effect (in its menu or the next one, as the pedal looks)
      routing   the original's Split / Path B / Merge modules: waveod's own routing took their place; they pass
                the signal
      missing   a waveod effect the pedal has not installed: kept, silent until it is
      replaced  the pedal has no such effect: the first one of the menu with its default values plays instead
      dropped   the menu is empty or unknown there: the block is left out"""
    def find(m):
        return next((it for it in catalogs.get(m) or () if it['id'] == id_), None)

    if menu == MENU_EQ and 0x01000070 <= id_ <= 0x01000072:
        return 'routing', menu, None
    it = find(menu)
    if it:
        return 'exact', menu, it
    it = find(menu + 1)
    if it:
        return 'exact', menu + 1, it
    if id_ >> 24 == 0x57 and menu not in (MENU_CLONE, MENU_IR):
        return 'missing', menu, None
    items = catalogs.get(menu) or ()
    if not items:
        return 'dropped', menu, None
    return 'replaced', menu, items[0]


def survey(fields, catalogs):
    """one entry per block of the chain, in signal order, then the blocks off the chain: dict(slot, position (-1 =
    off the chain), menu (tag), id, status (resolve), name (what plays there: the effect's, or the one that
    replaces it), on, note ('clone' / 'ir': it plays whatever the pedal holds in that capture / user IR slot)"""
    pos = {s: i for i, s in enumerate(fields['order'])}
    out = []
    for s in sorted(fields['slots'], key=lambda s: (pos.get(s['slot'], 99), s['slot'])):
        status, menu, it = resolve(catalogs, s['menu'], s['id'])
        note = ''
        if s['menu'] == MENU_CLONE and status == 'exact':
            note = 'clone'
        elif s['menu'] == MENU_IR and status == 'exact':
            note = 'ir'
        out.append(dict(slot=s['slot'], position=pos.get(s['slot'], -1),
                        menu=MENU_TAGS[menu] if 0 <= menu < len(MENU_TAGS) else str(menu), id=s['id'],
                        status=status, name=it['name'] if it else '', on=bool(s['on']), note=note))
    return out


def index_lookup(catalogs):
    """index_of for to_preset from the same catalogs"""
    def index_of(menu, id_):
        status, m, it = resolve(catalogs, menu, id_)
        return it['index'] if status == 'exact' and m == menu else 0
    return index_of


def menus_of(fields):
    """the catalogs survey() needs: each used menu and the next one"""
    out = set()
    for s in fields['slots']:
        out.update((s['menu'], s['menu'] + 1))
    return sorted(m for m in out if 0 <= m < len(MENU_TAGS))
