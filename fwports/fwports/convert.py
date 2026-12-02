"""From an effect of a sibling pedal's firmware to a block of waveod's (docs/fwports.md).

    delinked(recipe, effect)   the pre-linked module as a relocatable module ELF (delink.py), its RAM measured
    wrap(axf, ...)             that module as a block: its header rewritten as waveod's module header
                               (src/sdk/wvfx.h struct wvfx_module_header), and appended to its code the adapter
                               (adapter_blob.py: init / process calling the module's Init / Process), the adapter's
                               table, the descriptor (struct wvfx_desc), the parameters and their strings; every
                               pointer an R_ARM_ABS32 against the code region with its offset in place
    check(axf, block, params)  both in the emulator (emu.py), same signal and knobs: the same output, bit for bit

The module's own code, constants and statics stay as they were: the loader gives each slot its own copy of its
regions, so they work for any number of instances.
"""
import json
import math
import os
import random
import struct
import zlib

from fwports import adapter_blob as AB
from fwports import delink as DL

HERE = os.path.dirname(os.path.abspath(__file__))
IDS = os.path.join(HERE, 'data', 'ids.json')
REGION_NAMES = ['ER_IROM', 'ER_SROM', 'ER_IRAM', 'ER_SRAM']
REGION_FLAGS = [6, 2, 3, 3]
ABS32 = 2
WVFX_MAGIC, WVFX_ABI, MODULE_MAGIC = 0x58465657, 1, 0xFFAA55AA
DESC_SIZE, PARAM_SIZE = 48, 32
MAX_PARAMS = 15
PORT_BASE, PORT_FALLBACK = 0x4000, 0x6000          # the number of a port's id: from ids.json, or derived


class ConvertError(ValueError):
    pass


# ---------------------------------------------------------------- module ELF in and out

class Module:
    """regions {r: bytearray or None (cleared memory)}, sizes {r: bytes}, rels [(P, type, symbol value)]"""

    def __init__(self):
        self.regions, self.sizes, self.rels = {}, {}, []


def read_module(elf):
    elf = bytes(elf)
    if elf[:4] != b'\x7fELF':
        raise ConvertError('not an ELF file')
    shoff, = struct.unpack_from('<I', elf, 32)
    shnum, shstrndx = struct.unpack_from('<HH', elf, 48)
    secs = [struct.unpack_from('<10I', elf, shoff + 40 * i) for i in range(shnum)]
    so = secs[shstrndx][4]
    names = [elf[so + s[0]:elf.index(b'\0', so + s[0])].decode() for s in secs]
    m = Module()
    for i, (n, s) in enumerate(zip(names, secs)):
        for r, rn in enumerate(REGION_NAMES):
            if n.startswith(rn):
                if s[3] >> 28 != r:
                    raise ConvertError('%s at %#x' % (n, s[3]))
                m.regions[r] = bytearray(elf[s[4]:s[4] + s[5]]) if s[1] != 8 else None
                m.sizes[r] = s[5]
    for s in secs:
        if s[1] != 9:
            continue
        st = secs[s[6]]
        for j in range(s[5] // 8):
            P, info = struct.unpack_from('<II', elf, s[4] + 8 * j)
            value, size, sinfo, other, shndx = struct.unpack_from('<IIBBH', elf, st[4] + 16 * (info >> 8) + 4)
            if shndx == 0 or (sinfo & 0xf) not in (1, 2, 3):
                continue
            m.rels.append((P, info & 0xff, value))
    if 0 not in m.regions or m.regions[0] is None or len(m.regions[0]) < 0x28:
        raise ConvertError('no code region')
    if struct.unpack_from('<I', m.regions[0], 0x24)[0] != MODULE_MAGIC:
        raise ConvertError('no module header (magic 0xFFAA55AA at +0x24)')
    return m


def write_module(m):
    shstr = bytearray(b'\0')

    def sname(t):
        o = len(shstr)
        shstr.extend(t.encode() + b'\0')
        return o
    order = sorted(m.sizes)
    ehsize, phsize = 52, 32
    start = ehsize + phsize * len(order)
    body, sh, ph, index = bytearray(), [[0] * 10], [], {}
    for r in order:
        while (start + len(body)) % 8:
            body.append(0)
        off = start + len(body)
        d = m.regions[r]
        if d is not None:
            body += d
        index[r] = len(sh)
        va = r << 28
        sh.append([sname(REGION_NAMES[r]), 1 if d is not None else 8, REGION_FLAGS[r], va, off, m.sizes[r], 0, 0, 8, 0])
        ph.append((1, off, va, va, len(d) if d is not None else 0, m.sizes[r], {6: 5, 2: 4, 3: 6}[REGION_FLAGS[r]], 8))
    symtab, symidx = bytearray(16), {}
    for v in sorted({v for _, _, v in m.rels}):
        if v >> 28 not in index:
            raise ConvertError('a relocation into %s, which the module does not have' % REGION_NAMES[v >> 28 & 3])
        symidx[v] = len(symtab) // 16
        symtab += struct.pack('<IIIBBH', 0, v, 0, 1, 0, index[v >> 28])            # STT_OBJECT, local, unnamed
    rel = b''.join(struct.pack('<II', P, symidx[v] << 8 | t) for P, t, v in sorted(m.rels))

    def add(name, typ, data, link=0, info=0, align=4, entsize=0):
        while (start + len(body)) % 4:
            body.append(0)
        off = start + len(body)
        body.extend(data)
        sh.append([sname(name), typ, 0, 0, off, len(data), link, info, align, entsize])
        return len(sh) - 1
    symi = add('.symtab', 2, symtab, 0, len(symtab) // 16, 4, 16)
    sh[symi][6] = add('.strtab', 3, b'\0', align=1)
    add('.rel.dyn', 9, rel, symi, 0, 4, 8)
    name_at = sname('.shstrtab')
    shi = add('.shstrtab', 3, bytes(shstr), align=1)
    sh[shi][0], sh[shi][5] = name_at, len(shstr)
    body[sh[shi][4] - start:] = bytes(shstr)
    while (start + len(body)) % 4:
        body.append(0)
    shoff = start + len(body)
    out = bytearray(b'\x7fELF\x01\x01\x01' + b'\0' * 9 + struct.pack(
        '<HHIIIIIHHHHHH', 2, 40, 1, 0, ehsize, shoff, 0x05000400, ehsize, phsize, len(ph), 40, len(sh), shi))
    for p in ph:
        out += struct.pack('<8I', *p)
    out += body
    for s in sh:
        out += struct.pack('<10I', *s)
    return bytes(out)


# ---------------------------------------------------------------- ids

def port_id(orig_id, menu):
    """the block's id: WVFX_ID(menu, n), n from ids.json (the same for everyone who converts the same effect,
    so presets find it), or derived from the original's id when the table does not have it"""
    try:
        with open(IDS, encoding='utf-8') as f:
            table = json.load(f)['ids']
    except (OSError, ValueError, KeyError):
        table = {}
    n = table.get('%#010x' % orig_id)
    n = int(n, 16) if n else PORT_FALLBACK + (zlib.crc32(struct.pack('<I', orig_id)) & 0x1fff)
    return 0x57000000 | menu << 16 | n


def update_ids(orig_ids):
    """maintainers: give the ids the table lacks the next numbers (the table only grows)"""
    try:
        with open(IDS, encoding='utf-8') as f:
            d = json.load(f)
    except (OSError, ValueError):
        d = dict(about='fwports: the number of each converted effect\'s id (WVFX_ID(menu, n)), by the original\'s id. '
                       'Only grows: a preset finds its blocks by id.', ids={})
    table = d['ids']
    nxt = max([int(v, 16) for v in table.values()] + [PORT_BASE - 1]) + 1
    added = 0
    for i in sorted(orig_ids):
        k = '%#010x' % i
        if k not in table:
            table[k] = '%#06x' % nxt
            nxt += 1
            added += 1
    with open(IDS, 'w', encoding='utf-8', newline='\n') as f:
        json.dump(d, f, indent=1)
    return added


# ---------------------------------------------------------------- the conversion

def delinked(recipe, effect):
    """(module ELF, notes) of a firmware effect (firmware.effects): delinked, its RAM measured in the emulator"""
    m = DL.GpModule(effect['entry'], effect['raw'], recipe['mem'])
    m.scan()
    if m.external:
        raise ConvertError('it reads the %s app\'s own memory (%s)' % (recipe['name'], ', '.join(
            '%#x' % v for _, _, v in sorted(m.external)[:3])))
    hit = DL.measure(m)
    _, top = m.sizes(m.scan())
    iram = DL.align(max(hit.get(DL.IRAM, 0), top.get(DL.IRAM, -4) + 4), 0x10) or None
    sram = DL.align(max(hit.get(DL.SRAM, 0), top.get(DL.SRAM, -4) + 4), 0x10) or None
    elf, sizes, _, nrel = m.to_elf(iram, sram)
    return elf, dict(relocs=nrel, iram=sizes.get(DL.IRAM, 0), sram=sizes.get(DL.SRAM, 0))


def _resolved(m, P):
    """the address an absolute word of the code region holds after relocation (region | offset)"""
    w, = struct.unpack_from('<I', m.regions[0], P)
    for p, t, v in m.rels:
        if p == P:
            if t != ABS32:
                raise ConvertError('the header word at %#x has relocation type %d' % (P, t))
            return (v + w) & 0xffffffff
    return w


def wrap(axf, *, wid, menu, name, category, params):
    """an original module ELF (axf) as a block of waveod's module ELF; params: the original's records
    [dict(name, min, max, step, default, idx, flags=[f1, f2, f3])]"""
    if len(params) > MAX_PARAMS:
        raise ConvertError('%d parameters (a block has %d at most)' % (len(params), MAX_PARAMS))
    m = read_module(axf)
    init, process = _resolved(m, 0x1c), _resolved(m, 0x20)
    if init >> 28 or process >> 28 or not init & 1 or not process & 1:
        raise ConvertError('Init %#x / Process %#x are not Thumb code in the module' % (init, process))
    code = m.regions[0]
    # the header: waveod's (magic, abi, the descriptor), the module's Init / Process taken out of it
    m.rels = [r for r in m.rels if r[0] not in (0x0c, 0x14, 0x1c, 0x20)]
    struct.pack_into('<IIIII', code, 4, WVFX_MAGIC, WVFX_ABI, 0, 0, 0)
    struct.pack_into('<II', code, 0x1c, 0, 0)

    def pad(a):
        while len(code) % a:
            code.append(0)

    def pointer(at, target):                     # a word of the code region pointing into it
        struct.pack_into('<I', code, at, target)
        m.rels.append((at, ABS32, 0))
    # the adapter
    pad(8)
    x = len(code)
    code += AB.CODE
    for P in AB.RELOCS:
        w, = struct.unpack_from('<I', code, x + P)
        pointer(x + P, x + w)
    pointer(x + AB.TABLE, init)
    pointer(x + AB.TABLE + 4, process)
    # the descriptor, the parameters, the strings
    pad(4)
    d = len(code)
    code += bytes(DESC_SIZE)
    pa = len(code)
    code += bytes(PARAM_SIZE * len(params))
    strings = {}

    def string(text):
        if text not in strings:
            strings[text] = len(code)
            code.extend(text.encode('latin-1', 'replace') + b'\0')
        return strings[text]
    struct.pack_into('<IIIBBBB', code, d, WVFX_MAGIC, WVFX_ABI, wid, menu, len(params), 0, 0)
    pointer(d + 16, string(name[:23]))
    pointer(d + 20, string(category))
    if params:
        pointer(d + 24, pa)
    struct.pack_into('<II', code, d + 28, AB.STATE_SIZE, 0)
    pointer(d + 36, x + AB.INIT)
    pointer(d + 40, x + AB.PROCESS)
    for i, p in enumerate(params):
        o = pa + PARAM_SIZE * i
        f1, f2, f3 = p['flags']
        struct.pack_into('<4fBBBB', code, o + 4, p['min'], p['max'], p['step'], p['default'], p['idx'], f3, f2, 0)
        pointer(o, string(p['name']))
    pad(4)
    pointer(0x0c, d)
    m.sizes[0] = len(code)
    return write_module(m)


def check(axf, block, params, blocks=120):
    """both modules in the emulator with the knobs at their default, maximum and minimum, noise in: (same output
    bit for bit, finite, [rms per setting])"""
    from fwports import emu
    rnd = random.Random(3)
    audio = [(rnd.uniform(-.3, .3),) * 2 for _ in range(64 * blocks)]
    same, finite, rms = True, True, []
    for pick in ('default', 'max', 'min'):
        knobs = [0.0] * 16
        for p in params:
            knobs[p['idx']] = p[pick]
        a = emu.Emu(axf).run(knobs, audio, ctx=struct.pack('<I', 500))
        b = emu.Emu(block).run_block(knobs, audio)
        same &= a == b
        finite &= all(math.isfinite(l) and math.isfinite(r) and abs(l) < 50 for l, r in b)
        rms.append(math.sqrt(sum(l * l for l, r in b) / len(b)))
    return same, finite, rms
