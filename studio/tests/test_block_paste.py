"""The chunk setters the block clipboard uses (wvpreset): what each one writes, what it leaves alone.
No pedal needed: python tests/test_block_paste.py"""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from waveod_studio import i18n, wvpreset as WP     # noqa: E402

i18n.set_language('pt-BR')

failed = 0


def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what))
    failed += not cond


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

    print('%d failed' % failed)
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
