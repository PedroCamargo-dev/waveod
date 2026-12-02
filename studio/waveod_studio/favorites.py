"""waveod's favorites (src/fw/wv_favorite.h): a block saved by name, its model and knob values. The pedal keeps them
(protocol 17); here their record format, and the .wvfav files waveod Studio exports them to and imports them from.

Record: "WF" u8 version u8 flags, then chunks {u8 tag, u16 length, bytes}: 1 NAME, 2 MODEL (i8 menu, i16 index,
u32 id), 3 KNOBS (u8 n <= 32, f32 knob[n]), 4 NAMES (n x {u8 length, bytes}: the parameter on each knob word).

A .wvfav file is JSON: {"format": "waveod-favorites", "version": 1, "favorites": [favorite, ...]}, a favorite being
{"name", "default", "menu", "index", "id", "knobs": [{"value", "param"}, ...]} (param "" = no parameter there).
"""
import json
import struct

VERSION = 1
NAME_LEN = 16
KNOBS = 32
PNAME_LEN = 15
DEFAULT = 0x01
TAG_NAME, TAG_MODEL, TAG_KNOBS, TAG_NAMES = 1, 2, 3, 4
FILE_FORMAT = 'waveod-favorites'
FILE_VERSION = 1
EXT = '.wvfav'


class FavoriteError(ValueError):
    pass


def _cut(text, n):
    """at most n bytes of UTF-8, not cutting a character"""
    b = text.encode('utf-8')[:n]
    return b.decode('utf-8', 'ignore').encode('utf-8')


def encode(f):
    """a favorite (dict as decode gives) into its record"""
    name = _cut(f['name'].strip(), NAME_LEN)
    knobs = f.get('knobs', [])[:KNOBS]
    if not name or f['menu'] < 0:
        raise FavoriteError('a favorite needs a name and a model')

    def chunk(tag, body):
        return struct.pack('<BH', tag, len(body)) + body

    out = b'WF' + bytes([VERSION, DEFAULT if f.get('default') else 0])
    out += chunk(TAG_NAME, name)
    out += chunk(TAG_MODEL, struct.pack('<bhI', f['menu'], f.get('index', 0), f['id']))
    out += chunk(TAG_KNOBS, bytes([len(knobs)]) + b''.join(struct.pack('<f', k['value']) for k in knobs))
    out += chunk(TAG_NAMES, b''.join(bytes([len(p)]) + p for p in (_cut(k.get('param', ''), PNAME_LEN)
                                                                    for k in knobs)))
    return out


def decode(rec):
    """a record into a dict; FavoriteError when it is not one"""
    rec = bytes(rec)
    if len(rec) < 4 or rec[:2] != b'WF' or rec[2] != VERSION:
        raise FavoriteError('not a favorite')
    f = dict(name='', default=bool(rec[3] & DEFAULT), menu=-1, index=0, id=0, knobs=[])
    at, names = 4, []
    while at + 3 <= len(rec):
        tag, n = struct.unpack_from('<BH', rec, at)
        body = rec[at + 3:at + 3 + n]
        if len(body) < n:
            break
        at += 3 + n
        if tag == TAG_NAME and 0 < n <= NAME_LEN:
            f['name'] = body.decode('utf-8', 'replace')
        elif tag == TAG_MODEL and n >= 7:
            f['menu'], f['index'], f['id'] = struct.unpack_from('<bhI', body)
        elif tag == TAG_KNOBS and n >= 1 and body[0] <= KNOBS and n >= 1 + 4 * body[0]:
            f['knobs'] = [dict(value=v, param='') for v in struct.unpack_from('<%df' % body[0], body, 1)]
        elif tag == TAG_NAMES:
            p = 0
            while p < n and len(names) < KNOBS:
                k = body[p]
                names.append(body[p + 1:p + 1 + k][:PNAME_LEN].decode('utf-8', 'replace'))
                p += 1 + k
    if not f['name'] or f['menu'] < 0:
        raise FavoriteError('not a favorite')
    for k, p in zip(f['knobs'], names):
        k['param'] = p
    return f


def file_bytes(favorites):
    """favorites (dicts) as a .wvfav file"""
    doc = dict(format=FILE_FORMAT, version=FILE_VERSION,
               favorites=[dict(name=f['name'], default=bool(f.get('default')), menu=f['menu'], index=f.get('index', 0),
                               id=f['id'], knobs=[dict(value=k['value'], param=k.get('param', '')) for k in f['knobs']])
                          for f in favorites])
    return json.dumps(doc, indent=1, ensure_ascii=False).encode('utf-8')


def read_file(data):
    """the favorites of a .wvfav file (each checked by encoding it)"""
    try:
        doc = json.loads(bytes(data).decode('utf-8'))
    except (UnicodeDecodeError, ValueError) as e:
        raise FavoriteError('not a favorites file') from e
    if not isinstance(doc, dict) or doc.get('format') != FILE_FORMAT or doc.get('version') != FILE_VERSION:
        raise FavoriteError('not a favorites file')
    out = []
    for f in doc.get('favorites') or []:
        try:
            g = dict(name=str(f['name']), default=bool(f.get('default')), menu=int(f['menu']),
                     index=int(f.get('index', 0)), id=int(f['id']) & 0xFFFFFFFF,
                     knobs=[dict(value=float(k['value']), param=str(k.get('param', ''))) for k in f.get('knobs', [])])
            encode(g)
        except (KeyError, TypeError, ValueError, FavoriteError) as e:
            raise FavoriteError('a favorite in the file is damaged') from e
        out.append(g)
    return out
