"""The chunk setters and the stored-preset paste (wvpreset, blockpaste): what each one writes, what it
leaves alone. No pedal needed: python tests/test_block_paste.py"""
import math
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from waveod_studio import blockpaste as BP, controls as CT, i18n, webapp, wvpreset as WP     # noqa: E402

i18n.set_language('pt-BR')

failed = 0


def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what))
    failed += not cond


class Fake:
    """the pedal calls blockpaste.paste uses: get / put / rig / catalog"""
    def __init__(self, pr, origin=0, active=99, catalog=None):
        self.data, self.origin, self.active = pr.encode(), origin, active
        self.catalog_items, self.puts = catalog or [], []

    def get(self, index):
        return self.origin, self.data

    def put(self, index, data):
        self.data, self.puts = data, self.puts + [index]

    def rig(self):
        return {'index': self.active}

    def catalog(self, menu):
        return self.catalog_items


def clip(menu=8, index=5, id_=0x1234, on=1):
    return dict(menu=menu, index=index, id=id_, on=on, knobs=[float(i) for i in range(15)])


def cat(menu=8, index=5, id_=0x1234, kind='library'):
    return [dict(index=index, id=id_, kind=kind, name='Cloud', type='reverb')]


def same_model_preset():
    """two slots with the same model (slot 5 first in the chain), controls and an unknown chunk"""
    pr = WP.Preset()
    pr.set_main(dict(volume=42, pan=-3, bpm=140, fx_loop=1, exp_group=1, count=2, order=[5, 2]))
    pr.set_slot(5, 0, 8, 5, 0x1234, [9.0] * WP.KNOBS)
    pr.set_slot(2, 0, 8, 5, 0x1234, [7.0] * WP.KNOBS)
    pr.set_chunk(WP.QK, struct.pack('<3b3b', 5, 2, -1, 1, 2, 0))
    pr.set_chunk(WP.EXP, bytes([3, 2]) + struct.pack('<ff', 0.0, 10.0) + bytes(80))
    pr.set_controls(CT.Table([
        CT.Link(CT.MIDI_KEY + 20, CT.ALL, CT.PRESS, CT.MIDI, 5, 74, 0, 0, 0.0, 127.0),
        CT.Link(CT.EXP1A, CT.ALL, CT.PRESS, CT.PARAM, 5, 3, 0, 0, 0.0, 10.0),
        CT.Link(CT.A, CT.STOMP, CT.PRESS, CT.BLOCK, 5, 0)]))
    pr.set_chunk(99, b'abc')
    return pr


def refused(f, index, c, key, what, **params):
    try:
        BP.paste(f, index, c)
        check(False, what)
    except RuntimeError as e:
        check(str(e) == i18n.tr(key, **params), '%s (%s)' % (what, e))
        check(f.puts == [], '%s: nada escrito' % what)


def pasted(f, index, c, what):
    """paste and hand back (result, bytes written); a refusal is a FAIL here and gives (None, None)"""
    try:
        return BP.paste(f, index, c), f.data
    except RuntimeError as e:
        check(False, '%s (%s)' % (what, e))
        return None, None


def test_same_model():
    pr = same_model_preset()
    before = [(tag, body) for tag, body in pr.chunks if tag != WP.SLOT]
    f = Fake(pr, catalog=cat())
    got = BP.paste(f, 7, clip(on=1))
    check(got == dict(slot=5, replaced=True) and f.puts == [7],
          'mesmo modelo: substitui o primeiro da cadeia e grava uma vez (%s, puts %s)' % (got, f.puts))
    q = WP.Preset.decode(f.data)
    by = {s.slot: s for s in q.slots()}
    check(by[5].menu == 8 and by[5].index == 5 and by[5].id == 0x1234 and by[5].on == 1 and
          by[5].knobs == clip()['knobs'], 'mesmo modelo: on e os 15 knobs do clip')
    check(by[2].on == 0 and by[2].knobs == [7.0] * WP.KNOBS, 'mesmo modelo: o outro slot do mesmo modelo intacto')
    check([(tag, body) for tag, body in q.chunks if tag != WP.SLOT] == before,
          'mesmo modelo: MAIN, links, cenas, QK/EXP e chunks desconhecidos intactos')
    check(len(q.slots()) == 2 and q.main() == pr.main(), 'mesmo modelo: nenhum slot novo')

    f2 = Fake(pr, catalog=cat())
    BP.paste(f2, 7, clip(on=0))
    q2 = WP.Preset.decode(f2.data)
    check(next(s for s in q2.slots() if s.slot == 5).on == 0, 'on copiado (desligado) preservado')


def full_preset():
    pr = WP.Preset()
    pr.set_main(dict(volume=50, pan=0, bpm=120, fx_loop=0, exp_group=0, count=12,
                     order=list(range(12))))
    for s in range(12):
        pr.set_slot(s, 1, 1 + s, s, 0x200 + s, [0.0] * WP.KNOBS)
    return pr


def test_guards():
    pr = same_model_preset()
    refused(Fake(pr, origin=2, catalog=cat()), 7, clip(), 'py.block_paste_empty', 'lugar vazio recusado',
            label=WP.preset_label(7))
    for bad in (-1, 240):
        refused(Fake(pr, catalog=cat()), bad, clip(), 'py.block_paste_empty', 'índice %d fora de 0..239' % bad,
                label=bad)
    refused(Fake(pr, active=7, catalog=cat()), 7, clip(), 'py.block_paste_active', 'preset ativo recusado')
    refused(Fake(pr, catalog=cat(kind='routing')), 7, clip(), 'py.block_paste_routing', 'Split/Path B/Merge recusado')
    refused(Fake(pr, catalog=cat(kind='missing')), 7, clip(), 'py.block_paste_missing', 'bloco missing recusado')
    refused(Fake(pr, catalog=[]), 7, clip(), 'py.block_paste_missing', 'modelo ausente do catálogo recusado')
    refused(Fake(pr, catalog=cat()), 7, clip(menu=16), 'py.block_paste_missing', 'menu fora de 0..15 recusado')

    bad = clip()
    bad['knobs'] = bad['knobs'][:14]
    refused(Fake(pr, catalog=cat()), 7, bad, 'py.block_clip_bad', 'clip com 14 knobs recusado')
    bad = clip()
    bad['knobs'][7] = math.nan
    refused(Fake(pr, catalog=cat()), 7, bad, 'py.block_clip_bad', 'clip com NaN recusado')
    refused(Fake(pr, catalog=cat()), 7, clip(on=2), 'py.block_clip_bad', 'on fora de 0/1 recusado')

    refused(Fake(full_preset(), catalog=cat()), 7, clip(), 'py.block_paste_full', 'cadeia cheia recusada',
            label=WP.preset_label(7))


def message(f, index, c):
    try:
        BP.paste(f, index, c)
    except RuntimeError as e:
        return str(e)
    return ''


def test_labels():
    """the messages carry the preset label instead of the literal {label} placeholder"""
    pr = same_model_preset()
    msg = message(Fake(pr, origin=2, catalog=cat()), 0, clip())
    check('01A' in msg and '{label}' not in msg, 'lugar vazio: rótulo 01A preenchido (%s)' % msg)
    msg = message(Fake(pr, catalog=cat()), 240, clip())
    check('240' in msg and '{label}' not in msg, 'índice fora de 0..239: o índice no rótulo (%s)' % msg)
    msg = message(Fake(full_preset(), catalog=cat()), 6, clip())
    check('02C' in msg and '{label}' not in msg, 'cadeia cheia: rótulo 02C preenchido (%s)' % msg)


def append_preset():
    """slots 0..2 with stale chunks (MAIN.count 0, so the chain is empty), slot 3 free; every leftover that
    points at slot 3 (route cell, scene params, controls, QK/EXP/CTRL) plus chunks to keep"""
    pr = WP.Preset()
    pr.name = 'dest'
    for s in range(3):
        pr.set_slot(s, 1, 1 + s, s, 0x100 + s, [float(s)] * WP.KNOBS)
    pr.set_main(dict(volume=42, pan=-3, bpm=140, fx_loop=1, exp_group=1, count=0, order=[-1] * WP.SLOTS))
    route = struct.pack('<4b12b6B', 0, 1, 1, 4, *([-1] * WP.SLOTS), *([50] * 6))
    pr.set_chunk(WP.ROUTE, route)
    pr.set_route_cell(3, 5)
    pr.set_scenes(dict(active=1, params=[dict(slot=3, knob=2, values=[0.25] * WP.SCENE_COUNT),
                                         dict(slot=1, knob=1, values=[0.5] * WP.SCENE_COUNT)],
                       scenes=[dict(name='A', on={0: True, 1: False, 2: True}),
                               dict(name='B', on={0: False, 1: True, 2: True}),
                               dict(name='C', on={0: True, 1: True, 2: False}),
                               dict(name='D', on={0: True, 1: False, 2: False})]))
    pr.set_controls(CT.Table([
        CT.Link(CT.MIDI_KEY + 20, CT.ALL, CT.PRESS, CT.MIDI, 3, 74, 0, 0, 0.0, 127.0),
        CT.Link(CT.MIDI_KEY + 21, CT.ALL, CT.PRESS, CT.MIDI, 2, 75, 0, 0, 0.0, 127.0),
        CT.Link(CT.EXP1A, CT.ALL, CT.PRESS, CT.PARAM, 3, 2, 0, 0, 0.0, 10.0),
        CT.Link(CT.EXP1B, CT.ALL, CT.PRESS, CT.PARAM, 1, 1, 0, 0, 0.0, 5.0),
        CT.Link(CT.A, CT.STOMP, CT.PRESS, CT.BLOCK, 3, 0),
        CT.Link(CT.B, CT.STOMP, CT.PRESS, CT.BLOCK, 1, 0)]))
    pr.set_chunk(WP.QK, struct.pack('<3b3b', 3, 1, -1, 2, 3, 0))
    exp = bytearray(90)
    struct.pack_into('<bbff', exp, 0, 3, 2, 0.0, 10.0)
    struct.pack_into('<bbff', exp, 10, 1, 1, 1.0, 2.0)
    pr.set_chunk(WP.EXP, bytes(exp))
    ctrl = bytearray(60)
    ctrl[3] = ctrl[15] = 1                     # slot 3 in the columns of CTRL 1 and CTRL 2
    ctrl[25] = 1                               # slot 1, CTRL 3: stays
    pr.set_chunk(WP.CTRL, bytes(ctrl))
    pr.set_chunk(WP.FS, bytes([1, 8]) + bytes(50))
    pr.set_chunk(99, b'xyz')
    return pr


def test_append(origin):
    pr = append_preset()
    fs = pr.chunk(WP.FS)
    f = Fake(pr, origin=origin, catalog=cat())
    got, data = pasted(f, 9, clip(on=1), 'acrescentar (origin %d)' % origin)
    if data is None:
        return
    check(got == dict(slot=3, replaced=False) and f.puts == [9],
          'acrescentar (origin %d): primeiro slot sem SLOT, grava uma vez (%s, puts %s)' % (origin, got, f.puts))
    q = WP.Preset.decode(data)
    check(q.main() == dict(volume=42, pan=-3, bpm=140, fx_loop=1, exp_group=1, count=1, order=[3]),
          'acrescentar: MAIN.order/count com os outros campos preservados')
    s = next(x for x in q.slots() if x.slot == 3)
    check((s.menu, s.index, s.id, s.on, s.knobs) == (8, 5, 0x1234, 1, clip()['knobs']),
          'acrescentar: SLOT com o modelo, on e os 15 knobs do clip')
    rb = q.chunk(WP.ROUTE)
    cells = [c - 256 if c > 127 else c for c in rb[4:4 + WP.SLOTS]]
    check(cells[3] == -1 and cells[:3] == [-1, -1, -1] and rb[1:4] == bytes([1, 1, 4]),
          'acrescentar: ROUTE.cell do slot -1 e o resto da rota preservado')
    sc = q.scenes()
    check(sc['active'] == 1 and [x['name'] for x in sc['scenes']] == ['A', 'B', 'C', 'D'],
          'acrescentar: as cenas e a ativa preservadas')
    check(all(x['on'].get(3) for x in sc['scenes']), 'acrescentar: o bloco ligado nas 4 cenas')
    check([x['slot'] for x in sc['params']] == [1], 'acrescentar: params do slot 3 removidos, os do slot 1 ficam')
    t = CT.Table.decode(q.chunk(WP.CONTROLS))
    check([(l.action, l.slot) for l in t.links] ==
          [(CT.MIDI, 3), (CT.MIDI, 2), (CT.PARAM, 1), (CT.BLOCK, 1)],
          'acrescentar: MIDI e os links dos outros slots ficam; PARAM/BLOCK do slot 3 somem')
    check(struct.unpack('<3b3b', q.chunk(WP.QK)) == (-1, 1, -1, 0, 3, 0),
          'acrescentar: QK do slot 3 esquecido, os outros alvos ficam')
    check(struct.unpack_from('<bbff', q.chunk(WP.EXP), 0) == (-1, 0, 0.0, 100.0) and
          struct.unpack_from('<bbff', q.chunk(WP.EXP), 10) == (1, 1, 1.0, 2.0),
          'acrescentar: EXP do slot 3 esquecido, os outros ficam')
    ctrl = q.chunk(WP.CTRL)
    check(ctrl[3] == 0 and ctrl[15] == 0 and ctrl[25] == 1,
          'acrescentar: coluna CTRL do slot 3 zerada, a do slot 1 fica')
    check(q.chunk(WP.FS) == fs and q.chunk(99) == b'xyz',
          'acrescentar: FS e chunk desconhecido preservados')
    check(WP.Preset.decode(q.encode()).encode() == q.encode(), 'acrescentar: decode(encode()) estável')


def test_append_off():
    pr = append_preset()
    f = Fake(pr, catalog=cat())
    _, data = pasted(f, 9, clip(on=0), 'acrescentar com on=0')
    if data is None:
        return
    sc = WP.Preset.decode(data).scenes()
    check(all(not x['on'].get(3) for x in sc['scenes']), 'acrescentar com on=0: o bloco desligado nas 4 cenas')


def test_append_missing_id():
    """clip id 0 resolved by library index: the appended SLOT carries the catalog item's real id, not 0"""
    pr = append_preset()
    f = Fake(pr, catalog=[dict(index=5, id=0x1234, kind='library', name='Cloud', type='reverb')])
    got, data = pasted(f, 9, clip(index=5, id_=0), 'clip sem id, modelo novo')
    if data is None:
        return
    s = next(x for x in WP.Preset.decode(data).slots() if x.slot == 3)
    check(got == dict(slot=3, replaced=False) and (s.menu, s.index, s.id) == (8, 5, 0x1234) and
          s.on == 1 and s.knobs == clip()['knobs'],
          'clip sem id: o SLOT novo usa o index/id do catálogo, não 0')


def test_empty_chain():
    pr = WP.Preset()
    pr.set_main(dict(volume=50, pan=0, bpm=120, fx_loop=0, exp_group=0, count=0, order=[-1] * WP.SLOTS))
    f = Fake(pr, catalog=cat())
    _, data = pasted(f, 1, clip(), 'preset válido de cadeia vazia')
    if data is None:
        return
    q = WP.Preset.decode(data)
    check(q.main() == dict(volume=50, pan=0, bpm=120, fx_loop=0, exp_group=0, count=1, order=[0]) and
          next(s for s in q.slots() if s.slot == 0).menu == 8,
          'preset válido de cadeia vazia: o bloco entra no slot 0')

    bare = WP.Preset()
    f2 = Fake(bare, catalog=cat())
    _, data2 = pasted(f2, 1, clip(), 'sem chunk MAIN')
    if data2 is None:
        return
    q2 = WP.Preset.decode(data2)
    m = q2.main()
    check(m == dict(volume=50, pan=0, bpm=120, fx_loop=0, exp_group=0, count=1, order=[0]),
          'sem chunk MAIN: os padrões e o bloco no slot 0 (%s)' % (m,))


def test_short_scenes():
    """a SCENES chunk with fewer than four scenes: the paste widens it without losing the scene parameters"""
    pr = WP.Preset()
    pr.set_main(dict(volume=50, pan=0, bpm=120, fx_loop=0, exp_group=0, count=0, order=[-1] * WP.SLOTS))
    body = bytes([0, 1]) + struct.pack('<HB', 1, 1) + b'A' + bytes([1]) + struct.pack('<BBf', 3, 2, 0.5)
    pr.set_chunk(WP.SCENES, body)
    _, data = pasted(Fake(pr, catalog=cat()), 0, clip(), 'cenas com menos de quatro')
    if data is None:
        return
    sc = WP.Preset.decode(data).scenes()
    check(len(sc['params']) == 1 and sc['params'][0]['values'] == [0.5] * WP.SCENE_COUNT and
          all(x['on'].get(0) for x in sc['scenes']),
          'cenas com menos de quatro: o chunk é reescrito com 4 cenas e o parâmetro repetido')


def test_legacy():
    pr = append_preset()
    pr.chunks = [(t, b) for t, b in pr.chunks if t not in (WP.CONTROLS, WP.SCENES, WP.ROUTE, WP.QK, WP.EXP)]
    fs = pr.chunk(WP.FS)
    f = Fake(pr, catalog=cat())
    _, data = pasted(f, 3, clip(), 'preset legado')
    if data is None:
        return
    q = WP.Preset.decode(data)
    check(q.chunk(WP.CONTROLS) is None and q.chunk(WP.SCENES) is None and q.chunk(WP.ROUTE) is None and
          q.chunk(WP.QK) is None and q.chunk(WP.EXP) is None,
          'preset legado: nenhum chunk novo além do SLOT')
    check(q.chunk(WP.CTRL)[3] == q.chunk(WP.CTRL)[15] == 0 and q.chunk(WP.FS) == fs,
          'preset legado: coluna CTRL do slot zerada, FS intacto')
    check(next(s for s in q.slots() if s.slot == 3).menu == 8 and q.main()['order'] == [3],
          'preset legado: continua válido com o bloco no slot 3')


def test_index_fallback():
    """a clip without an id is the same model by library index, in the catalog and in the chain"""
    pr = WP.Preset()
    pr.set_main(dict(volume=50, pan=0, bpm=120, fx_loop=0, exp_group=0, count=1, order=[4]))
    pr.set_slot(4, 1, 8, 5, 0, [3.0] * WP.KNOBS)
    f = Fake(pr, catalog=[dict(index=5, id=0, kind='library', name='Cloud', type='reverb')])
    got, data = pasted(f, 2, clip(index=5, id_=0), 'clip sem id')
    if data is None:
        return
    q = WP.Preset.decode(data)
    check(got == dict(slot=4, replaced=True) and
          next(s for s in q.slots() if s.slot == 4).knobs == clip()['knobs'],
          'sem id: o modelo é achado pelo índice da biblioteca, sem slot novo')


def test_stale_id():
    """a nonzero id the catalog no longer has is refused, not rescued by whatever holds the library index"""
    pr = same_model_preset()
    f = Fake(pr, catalog=cat(id_=0x9999))
    refused(f, 7, clip(), 'py.block_paste_missing', 'id obsoleto recusado')
    check(f.puts == [], 'id obsoleto: nada escrito')


def test_same_model_keeps_destination_id():
    """matched by library index (clip id 0): the destination's own id/index stay, only on and the knobs change"""
    pr = WP.Preset()
    pr.set_main(dict(volume=50, pan=0, bpm=120, fx_loop=0, exp_group=0, count=1, order=[4]))
    pr.set_slot(4, 1, 8, 5, 0xBEEF, [3.0] * WP.KNOBS)
    f = Fake(pr, catalog=[dict(index=5, id=0, kind='library', name='Cloud', type='reverb')])
    got, data = pasted(f, 2, clip(index=5, id_=0), 'clip sem id, mesmo índice')
    if data is None:
        return
    s = next(x for x in WP.Preset.decode(data).slots() if x.slot == 4)
    check(got == dict(slot=4, replaced=True) and (s.menu, s.index, s.id) == (8, 5, 0xBEEF) and
          s.on == 1 and s.knobs == clip()['knobs'],
          'mesmo modelo por índice: o id/index do destino sobrevivem')


def main():
    p = WP.Preset()
    p.set_main(dict(volume=42, pan=-3, bpm=140, fx_loop=1, exp_group=1, count=2, order=[1, 4] + [-1] * 10))
    q = WP.Preset.decode(p.encode())
    check(q.main() == dict(volume=42, pan=-3, bpm=140, fx_loop=1, exp_group=1, count=2, order=[1, 4]),
          'MAIN ida e volta')
    p.set_slot(3, 0, 8, 5, 0x12345678, [float(i) for i in range(15)])
    q = WP.Preset.decode(p.encode())
    s = next(x for x in q.slots() if x.slot == 3)
    check(s.on == 0 and s.menu == 8 and s.index == 5 and s.id == 0x12345678 and s.knobs == [float(i) for i in range(15)],
          'SLOT com 15 knobs e estado desligado')
    p.set_chunk(99, b'abc')                      # um chunk que o wvpreset não conhece
    p.set_slot(3, 1, 8, 5, 0x12345678, [1.0] * 15)
    q = WP.Preset.decode(p.encode())
    check(q.chunk(99) == b'abc', 'chunk desconhecido preservado')
    check(len([x for x in q.slots() if x.slot == 3]) == 1, 'set_slot não duplica o SLOT')

    route = struct.pack('<4b12b6B', 0, 1, 1, 4, *([-1] * 12), *([50] * 6))
    p.set_chunk(WP.ROUTE, route)
    p.set_route_cell(3, 7)
    check(struct.unpack_from('<b', p.chunk(WP.ROUTE), 4 + 3)[0] == 7, 'ROUTE.cell escrito')
    p.set_chunk(WP.QK, struct.pack('<3b3b', 3, 1, -1, 0, 0, 0))
    p.forget_qk(3)
    check(struct.unpack('<3b3b', p.chunk(WP.QK)) == (-1, 1, -1, 0, 0, 0), 'QK do slot esquecido')
    exp = bytearray(90)
    for n in range(9):
        struct.pack_into('<bbff', exp, n * 10, 3, 2, 0.0, 10.0)
    p.set_chunk(WP.EXP, bytes(exp))
    p.forget_exp(3)
    check(struct.unpack_from('<bbff', p.chunk(WP.EXP), 30) == (-1, 0, 0.0, 100.0), 'EXP do slot esquecido')
    ctrl = bytearray(60)
    ctrl[3] = 1
    ctrl[12 + 3] = 1
    p.set_chunk(WP.CTRL, bytes(ctrl))
    p.set_ctrl_column(3)
    check(p.chunk(WP.CTRL)[3] == 0 and p.chunk(WP.CTRL)[15] == 0, 'coluna do CTRL zerada')

    test_same_model()
    test_index_fallback()
    test_stale_id()
    test_same_model_keeps_destination_id()
    test_guards()
    test_labels()
    test_append(0)
    test_append(1)
    test_append_off()
    test_append_missing_id()
    test_empty_chain()
    test_short_scenes()
    test_legacy()
    check(hasattr(webapp.Api, 'paste_block'), 'o RPC paste_block existe na Api')

    print('%d failed' % failed)
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
