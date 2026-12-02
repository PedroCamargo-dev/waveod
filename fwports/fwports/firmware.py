"""The firmware files fwports reads (docs/fwports.md), the recipes: each one is the exact USB update file of a
sibling pedal whose effect library fwports knows how to read.

  GP-200 (V1.8.2)  "FRMW" container, library in section 1
  QME-100 (V1.3.0) "HTFW" container, library in section 3 (Matribox II)

Both libraries hold pre-linked modules: each entry's code is linked to fixed per-menu addresses of the app
(MENU_MEM, from the app's table of each version), so a recipe holds only for the file it was made from (SHA-256).
The entry layout (both):

  +00 0 (the app writes 0xFFAA0000|index)  +04 total size  +08 code offset  +0C code size  +10 0x34
  +14 id  +18 SROM base  +1C Init  +20 Process  +24 0xFFAA55AA  +28 12-byte stub
  +34 id  +38 name  +3C category  +40 link id  +44 u8 nparams, u8 flags[3]  +48 params
  params: 24 bytes {u32 name, f32 min, max, step, default, u8 idx, f1, f2, f3}   (offsets entry-relative)
  [code offset, + code size) is copied to the menu's code address; the rest (GP-200) to its SDRAM (const data).

From matribox-studio (matribox/ports/gp200lib.py, qme100lib.py, gpport.py), where the ports were researched.
"""
import hashlib
import json
import os
import struct

HERE = os.path.dirname(os.path.abspath(__file__))

# per-menu fixed memory: code, code_cap, iram, iram_size, sram, sram_size
GP200_MEM = [
    (0x33200, 0x4000, 0x20204000, 0xe400, 0x815ba000, 0x56400),
    (0x37200, 0x2000, 0x20212400, 0x4400, 0x81610400, 0x0),
    (0x39200, 0x5400, 0x20216800, 0x22800, 0x81610400, 0x23000),
    (0x3e600, 0x27c00, 0x20239000, 0x0, 0x81633400, 0x23000),
    (0x66200, 0x2000, 0x20239000, 0x4000, 0x81656400, 0x0),
    (0x68200, 0x3400, 0x2023d000, 0x11800, 0x81656400, 0x1d800),
    (0x6b600, 0x2800, 0x2024e800, 0x400, 0x81673c00, 0x0),
    (0x6de00, 0x4000, 0x2024ec00, 0xe400, 0x81673c00, 0x56400),
    (0x71e00, 0x3000, 0x2025d000, 0xc00, 0x816ca000, 0x409c00),
    (0x74e00, 0x3000, 0x2025dc00, 0x400, 0x81ad3c00, 0x96000),
    (0x77e00, 0x200, 0x2025e000, 0x0, 0x81b69c00, 0x0),
]
QME100_MEM = [
    (0x4a600, 0xa400, 0x20204000, 0x12c00, 0x81497000, 0x23000),
    (0x54a00, 0xa400, 0x20216c00, 0x12c00, 0x814ba000, 0x23000),
    (0x5ee00, 0x5400, 0x20229800, 0x12c00, 0x814dd000, 0x23000),
    (0x64200, 0x1000, 0x2023c400, 0x800, 0x81500000, 0x0),
    (0x65200, 0x1000, 0x2023cc00, 0x800, 0x81500000, 0x0),
    (0x66200, 0x2000, 0x2023d400, 0x400, 0x81500000, 0x0),
    (0x68200, 0x3400, 0x2023d800, 0x11800, 0x81500000, 0x4e000),
    (0x6b600, 0x2800, 0x2024f000, 0x400, 0x8154e000, 0x0),
    (0x6de00, 0x4000, 0x2024f400, 0x8400, 0x8154e000, 0x0),
    (0x71e00, 0x3000, 0x20257800, 0xc00, 0x8154e000, 0x480000),
    (0x74e00, 0x3000, 0x20258400, 0x400, 0x819ce000, 0x7d400),
    (0x77e00, 0x200, 0x20258800, 0x0, 0x81a4b400, 0x0),
]

RECIPES = [
    dict(key='gp200', name='GP-200', maker='Valeton', version='V1.8.2', file='GP-200_USB_Firmware_V1.8.2.bin', new=39,
         sha256='c368618773097b07c556c951eb10792f9d57be929323366648eb6e083d0d23af', mem=GP200_MEM,
         # GP menu -> waveod menu (the rest by category); menus without an equivalent
         direct={2: 3, 3: 4, 6: 7, 7: 8, 8: 9, 9: 10}, skip={5, 10}, prefx=(0, 1, 4)),
    dict(key='qme100', name='Matribox II (QME-100)', maker='Sonicake', version='V1.3.0', file='QME-100_FW_USB_V1.3.0.bin',
         new=9,
         sha256='da4c40a48673c5c4e6ec37717f9cb78d0dc7c461eb5c47757d0a5f89398e5561', mem=QME100_MEM,
         # 3/4 FX loop (jacks the QME-200 lacks), 6 CAB IR engine, 11 volume
         direct={2: 4, 7: 7, 8: 8, 9: 9, 10: 10}, skip={3, 4, 6, 11}, prefx=(1,)),
]
# a pre-FX / NR / wah entry goes to the waveod menu of its category
BY_CATEGORY = {'Comp': 0, 'Boost': 0, 'Acoustic': 0, 'Gate': 0, 'Filter': 1, 'Pitch': 1, 'Special': 1,
               'Wah': 2, 'Auto Filter': 2, 'OD': 3}
MENU_TAGS = ('DYN', 'FX', 'WAH', 'DRV', 'AMP', 'CAB', 'IR', 'EQ', 'MOD', 'DLY', 'RVB', 'CLN', 'LOOP', 'SND', 'RTN',
             'VOL')


class FirmwareError(ValueError):
    pass


def u32(b, o):
    return struct.unpack_from('<I', b, o)[0]


def cstr(b, o):
    return b[o:b.index(b'\0', o)].decode('latin-1')


def qme200_ids():
    """the ids of the effects the QME-200's own firmware (V1.2.2) has: they are on the pedal already"""
    with open(os.path.join(HERE, 'data', 'qme200_ids.json'), encoding='utf-8') as f:
        return {int(x, 16) for x in json.load(f)['ids']}


def identify(data):
    """(recipe, library bytes) of a firmware file; FirmwareError when fwports has no recipe for it"""
    data = bytes(data)
    if data[:4] == b'HTFW' and data[0x0c:0x13] == b'QME-100':
        r = RECIPES[1]
        flash, off, size, tag = struct.unpack_from('<4I', data, 0x3c + 16 * 3)
        lib = data[0x78 + off:0x78 + off + size]
    elif data[:4] == b'FRMW' and data[0x10:0x17] == b'GP-200\0':
        r = RECIPES[0]
        off, size = struct.unpack_from('<II', data, 0x38)
        lib = data[0x30 + off:0x30 + off + size]
    elif data[:4] == b'FRMW' and data[0x10:0x17] == b'QME-200':
        raise FirmwareError('this is the QME-200\'s own firmware: its effects are on the pedal already')
    else:
        raise FirmwareError('not a GP-200 or QME-100 USB firmware file')
    if hashlib.sha256(data).hexdigest() != r['sha256']:
        raise FirmwareError('a %s firmware, but not %s (%s): the module addresses differ between versions, and fwports '
                            'knows only that one' % (r['name'], r['version'], r['file']))
    return r, lib


def parse_entry(raw):
    total, code_off, code_size, meta = struct.unpack_from('<4I', raw, 4)
    eid, srom, init, process, magic = struct.unpack_from('<5I', raw, 0x14)
    if magic != 0xFFAA55AA or total != len(raw):
        raise FirmwareError('a library entry without the module magic')
    id2, name_o, cat_o, link = struct.unpack_from('<IIIi', raw, 0x34)
    nparams = raw[0x44]
    params_o = u32(raw, 0x48)
    params = []
    for i in range(nparams):
        po, mn, mx, st, df, idx, f1, f2, f3 = struct.unpack_from('<I4f4B', raw, params_o + 24 * i)
        params.append(dict(name=cstr(raw, po), min=mn, max=mx, step=st, default=df, idx=idx, flags=[f1, f2, f3]))
    return dict(id=eid, name=cstr(raw, name_o), category=cstr(raw, cat_o), link_id=link, srom=srom, init=init,
                process=process, code_off=code_off, code_size=code_size, total=total, params=params)


def entries(lib):
    """[(entry dict with menu and index, raw bytes)] of a library"""
    ncat = u32(lib, 0x14)
    out = []
    for c in range(ncat):
        lo = u32(lib, 0x18 + 4 * c)
        for k in range(u32(lib, lo)):
            eo = u32(lib, lo + 4 + 4 * k)
            raw = lib[eo:eo + u32(lib, eo + 4)]
            e = parse_entry(raw)
            e.update(menu=c, index=k)
            out.append((e, raw))
    return out


def waveod_menu(recipe, e):
    """the waveod menu an entry goes to, or None"""
    if e['category'] == 'Boost':
        return 0
    if e['menu'] in recipe['direct']:
        return recipe['direct'][e['menu']]
    return BY_CATEGORY.get(e['category'])


def effects(data):
    """(recipe, [effect]) of a firmware file: one per id, the copy in the menu its category maps to first. Each:
    dict(id, name, category, menu (waveod's, or None), source (its menu.index), status, why, entry, raw); status
    'new' (fwports can convert it), 'on pedal' (the QME-200 has the same algorithm), 'skipped' (no waveod menu)."""
    r, lib = identify(data)
    have = qme200_ids()
    es = entries(lib)
    es.sort(key=lambda x: x[0]['menu'] in r['prefx'])         # the copy in a category menu first
    out, seen = [], set()
    for e, raw in es:
        if e['id'] in seen:
            continue
        seen.add(e['id'])
        menu = waveod_menu(r, e)
        x = dict(id=e['id'], name=e['name'], category=e['category'], menu=menu,
                 source='%d.%d' % (e['menu'], e['index']), status='new', why='', entry=e, raw=raw)
        if e['menu'] in r['skip']:
            x.update(status='skipped', why='menu %d of the %s has no equivalent here (Cab/IR engine, FX loop, '
                                           'volume)' % (e['menu'], r['name']))
        elif e['id'] in have:
            x.update(status='on pedal', why='the QME-200 has the same algorithm (id %#010x)' % e['id'])
        elif menu is None:
            x.update(status='skipped', why='no waveod menu for the category %r' % e['category'])
        out.append(x)
    out.sort(key=lambda x: (x['status'] != 'new', x['menu'] if x['menu'] is not None else 99, x['name'].lower()))
    return r, out
