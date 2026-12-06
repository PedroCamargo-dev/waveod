"""The community's library (wvlib) through its read API: the list of effects and the .elf.

    items = wvstore.list_effects(q='drive', menu='DRV')  # {v, total, menus, items}, normalised
    elf = wvstore.download('bd2-blues-u')                # the module's bytes (MAX_ELF at most)

Network only: nothing here touches the pedal. WAVEOD_WVLIB_URL picks the server (default https://wvlib.vercel.app);
StoreError carries a catalog text, so the page shows what went wrong.
"""
import json
import os
import re
import urllib.error
import urllib.parse
import urllib.request

from waveod_studio.i18n import tr

DEFAULT = 'https://wvlib.vercel.app'
TIMEOUT = 8.0
MAX_ELF = 512 * 1024
MAX_JSON = 1024 * 1024
SLUG = re.compile(r'^[a-z0-9][a-z0-9-]{0,79}$')
MENU = re.compile(r'^[A-Z]{2,8}$')


class StoreError(RuntimeError):
    pass


def base():
    """the server's address now (WAVEOD_WVLIB_URL, read on every call)"""
    return (os.environ.get('WAVEOD_WVLIB_URL') or DEFAULT).rstrip('/')


def _get(path, limit, too_big):
    req = urllib.request.Request(base() + path, headers={'Accept': 'application/json',
                                                         'User-Agent': 'waveod-studio/0.3'})
    try:
        with urllib.request.urlopen(req, timeout=TIMEOUT) as r:
            data = r.read(limit + 1)
    except urllib.error.HTTPError as e:
        raise StoreError(tr('py.wvlib_http', status=e.code)) from None
    except (urllib.error.URLError, TimeoutError, OSError):
        raise StoreError(tr('py.wvlib_offline')) from None
    if len(data) > limit:
        raise StoreError(tr(too_big, max=MAX_ELF // 1024))
    return data


# ---------------------------------------------------------------- normalising an item

def _text(v, limit):
    """a short text (stripped), or '' when it is not a string"""
    return v.strip()[:limit] if isinstance(v, str) else ''


def _int(v, hi=0x7FFFFFFF):
    """a non-negative whole number, or 0 when it is not one"""
    if isinstance(v, bool) or not isinstance(v, (int, float)) or v != v or abs(v) == float('inf'):
        return 0
    return max(0, min(hi, int(v)))


def _float(v):
    """the number, or None when it is not a finite one"""
    if isinstance(v, bool) or not isinstance(v, (int, float)) or v != v or abs(v) == float('inf'):
        return None
    return float(v)


def _item(raw):
    """one effect of the list, or None when it has no usable address"""
    if not isinstance(raw, dict):
        return None
    slug = raw.get('slug')
    if not isinstance(slug, str) or not SLUG.match(slug):
        return None
    menu, name = _text(raw.get('menu'), 8).upper(), _text(raw.get('name'), 80)
    if not MENU.match(menu) or not name:
        return None
    rating = raw.get('rating') if isinstance(raw.get('rating'), dict) else {}
    author = raw.get('author') if isinstance(raw.get('author'), dict) else {}
    count = _int(rating.get('count'))
    return dict(slug=slug, name=name, menu=menu, description=_text(raw.get('description'), 600),
                fileName=_text(raw.get('fileName'), 120), fileSize=_int(raw.get('fileSize')),
                abi=_int(raw.get('abi')), downloads=_int(raw.get('downloads')),
                rating=dict(avg=_float(rating.get('avg')) if count else None, count=count),
                author=dict(handle=_text(author.get('handle'), 60), name=_text(author.get('name'), 80)),
                createdAt=_text(raw.get('createdAt'), 40),
                download=_text(raw.get('download'), 200) or '/api/fx/%s/download' % slug)


def _menus(raw):
    """{tag: number of effects}, only the menus with effects"""
    if not isinstance(raw, dict):
        return {}
    out = {}
    for tag, n in raw.items():
        tag = _text(tag, 8).upper()
        if MENU.match(tag) and _int(n):
            out[tag] = _int(n)
    return out


# ---------------------------------------------------------------- the API

def list_effects(q='', menu=''):
    """the effects matching the search: {v: 1, total, menus, items}, the invalid items left out"""
    params = {}
    q = (q or '').strip()[:80]
    menu = (menu or '').strip()
    if q:
        params['q'] = q
    if menu:
        params['menu'] = menu
    path = '/api/effects' + ('?' + urllib.parse.urlencode(params) if params else '')
    try:
        doc = json.loads(_get(path, MAX_JSON, 'py.wvlib_answer'))
    except ValueError:
        raise StoreError(tr('py.wvlib_answer')) from None
    if not isinstance(doc, dict) or doc.get('v') != 1 or not isinstance(doc.get('items'), list):
        raise StoreError(tr('py.wvlib_answer'))
    items = [i for i in map(_item, doc['items']) if i]
    total = _int(doc.get('total'))
    return dict(v=1, total=total if total >= len(items) else len(items), menus=_menus(doc.get('menus')),
                items=items)


def download(slug):
    """an effect's .elf (MAX_ELF at most); the slug must be one of the API's addresses"""
    if not isinstance(slug, str) or not SLUG.match(slug):
        raise StoreError(tr('py.wvlib_bad_slug'))
    return _get('/api/fx/%s/download' % urllib.parse.quote(slug, safe=''), MAX_ELF, 'py.wvlib_too_big')
