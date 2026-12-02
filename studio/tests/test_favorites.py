"""The favorites' record format and .wvfav files (waveod_studio/favorites.py, as src/fw/wv_favorite.c).

    python tests/test_favorites.py

(test_emulator.py checks the records the firmware itself makes against this codec.)
"""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from waveod_studio import favorites as FV  # noqa: E402

failed = 0


def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what))
    failed += not cond


def fav(name='MEU TS', n=15, default=False):
    return dict(name=name, default=default, menu=3, index=7, id=0x02000010,
                knobs=[dict(value=0.5 * i, param='P%d' % i if i % 4 else '') for i in range(n)])


def main():
    f = fav(n=32, default=True)
    rec = FV.encode(f)
    g = FV.decode(rec)
    check(g == f, '32 knobs, their names and the default mark read back')
    check(rec[:4] == b'WF\x01\x01' and len(rec) < 4048, 'header and size (%d bytes)' % len(rec))
    tagged = rec[:4] + struct.pack('<BH', 99, 2) + b'xy' + rec[4:]
    check(FV.decode(tagged) == f, 'an unknown chunk skipped')
    for bad, what in ((b'XX\x01\x00', 'another magic'), (b'WF\x02\x00' + rec[4:], 'another version'), (rec[:10], 'cut short')):
        try:
            FV.decode(bad)
            check(False, what + ': refused')
        except FV.FavoriteError:
            check(True, what + ': refused')
    try:
        FV.encode(dict(fav(), name='  '))
        check(False, 'no name: refused')
    except FV.FavoriteError:
        check(True, 'no name: refused')
    long = dict(fav(), name='UM NOME COMPRIDO DEMAIS')
    check(FV.decode(FV.encode(long))['name'] == 'UM NOME COMPRIDO', 'the name cut at 16 bytes')
    accents = dict(fav(), name='AÇÃOÇÃOÇÃOÇÃO')
    check(len(FV.decode(FV.encode(accents))['name'].encode('utf-8')) <= 16, 'a name with accents cut on a character')

    data = FV.file_bytes([fav('A'), fav('B', 4, True)])
    back = FV.read_file(data)
    check([x['name'] for x in back] == ['A', 'B'] and back[1]['default'] and len(back[1]['knobs']) == 4,
          '.wvfav: two favorites back')
    for bad, what in ((b'not json', 'not JSON'), (b'{"format": "other", "version": 1}', 'another format'),
                      (b'{"format": "waveod-favorites", "version": 1, "favorites": [{"name": "X"}]}', 'a damaged one')):
        try:
            FV.read_file(bad)
            check(False, '.wvfav %s: refused' % what)
        except FV.FavoriteError:
            check(True, '.wvfav %s: refused' % what)
    print('all ok' if not failed else '%d failed' % failed)
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
