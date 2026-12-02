"""A conversion run (docs/fwports.md): what the window and the command line both do.

    scan(path)                       the firmware's effects (firmware.effects), for a list
    convert(path, outdir, ids, ...)  the chosen effects as blocks: <outdir>/<Name>.elf each, and fwports.json (what
                                     was made, from what, and how each one checked)
"""
import json
import os
import time

from fwports import convert as C
from fwports import firmware as F


def safe(name):
    return ''.join(c if c.isalnum() or c in '-_' else '_' for c in name).strip('_') or 'effect'


def view(x):
    """an effect for the list (no bytes)"""
    return dict(id='%#010x' % x['id'], name=x['name'], category=x['category'],
                menu=F.MENU_TAGS[x['menu']] if x['menu'] is not None else None, source=x['source'],
                status=x['status'], why=x['why'], params=len(x['entry']['params']))


def scan(path):
    data = open(path, 'rb').read()
    r, ef = F.effects(data)
    return dict(path=path, key=r['key'], recipe=r['name'], version=r['version'], effects=[view(x) for x in ef])


def convert(path, outdir, ids=None, check=True, log=print, on_item=None, cancel=None):
    """convert the effects whose ids (ints) are in ids (None: every 'new' one) into outdir; on_item(record, done,
    total) after each; cancel() stops before the next. Returns the records."""
    data = open(path, 'rb').read()
    r, ef = F.effects(data)
    todo = [x for x in ef if x['status'] == 'new' and (ids is None or x['id'] in ids)]
    os.makedirs(outdir, exist_ok=True)
    records = []
    for k, x in enumerate(todo):
        if cancel and cancel():
            log('cancelled')
            break
        rec = dict(view(x), status='failed', file=None, block_id=None, bytes=0, iram=0, sram=0, same=None,
                   finite=None, why='')
        t = time.time()
        try:
            params = x['entry']['params']
            axf, notes = C.delinked(r, x)
            wid = C.port_id(x['id'], x['menu'])
            block = C.wrap(axf, wid=wid, menu=x['menu'], name=x['name'], category=x['category'] or r['name'],
                           params=params)
            rec.update(block_id='%#010x' % wid, bytes=len(block), iram=notes['iram'], sram=notes['sram'])
            if check:
                same, finite, rms = C.check(axf, block, params)
                rec.update(same=same, finite=finite)
                if not same:
                    raise C.ConvertError('the block\'s output is not the original\'s')
            fn = safe(x['name']) + '.elf'
            with open(os.path.join(outdir, fn), 'wb') as f:
                f.write(block)
            rec.update(status='ok', file=fn)
            log('%-16s %s %5d bytes  IRAM %6d  SRAM %7d  %s%s (%.1f s)' % (
                x['name'], rec['block_id'], len(block), notes['iram'], notes['sram'],
                'bit for bit' if rec['same'] else 'not checked', '' if rec['finite'] in (None, True) else ', NOT FINITE',
                time.time() - t))
        except Exception as ex:                  # noqa: BLE001 - the others go on; the record says why
            rec['why'] = str(ex) or type(ex).__name__
            log('%-16s FAILED: %s' % (x['name'], rec['why']))
        records.append(rec)
        if on_item:
            on_item(rec, k + 1, len(todo))
    with open(os.path.join(outdir, 'fwports.json'), 'w', encoding='utf-8', newline='\n') as f:
        json.dump(dict(firmware=os.path.basename(path), recipe=r['name'], version=r['version'],
                       made=time.strftime('%Y-%m-%d %H:%M'), blocks=records), f, indent=1, ensure_ascii=False)
    return records
