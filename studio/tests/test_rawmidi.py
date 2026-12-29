"""O transporte rawmidi do Linux (ALSA `hw:` direto, sem sequenciador): o que dá para testar sem pedal —
o recorte das mensagens SysEx de um fluxo de bytes, a leitura de /proc/asound/cards e a escolha do backend
do htmidi.Port.

    python tests/test_rawmidi.py
"""
import errno
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..'))

from waveod_studio.usb import htmidi, rawmidi      # noqa: E402

failed = 0


def check(cond, what):
    global failed
    print('%s  %s' % ('ok  ' if cond else 'FAIL', what))
    failed += not cond


CARDS = """ 0 [PCH            ]: HDA-Intel - HDA Intel PCH
                      HDA Intel PCH at 0xfbf10000 irq 55
 2 [U20            ]: USB-Audio - USB PHY 2.0
                      Jieli Technology USB PHY 2.0 at usb-0000:00:14.0-3, high speed
 3 [PRO            ]: USB-Audio - Matribox II PRO
                      Sonicake Matribox II PRO at usb-0000:00:14.0-5, high speed
"""


def test_split_sysex():
    m1 = b'\xf0\x7e\x48\x01\xf7'
    m2 = b'\xf0\x21\x25\x4d\x50\x00\x00\x01\x12\x00\x00\x00\x00\xf7'
    msgs, rest = rawmidi.split_sysex(m1)
    check(msgs == [m1] and rest == b'', 'uma mensagem completa sai inteira')

    msgs, rest = rawmidi.split_sysex(b'\x90\x40\x7f' + m1 + b'\xf8' + m2)
    check(msgs == [m1, m2] and rest == b'', 'bytes que não são SysEx são ignorados')

    msgs, rest = rawmidi.split_sysex(m1 + m2[:-2])
    check(msgs == [m1] and rest == m2[:-2], 'a mensagem incompleta fica para a próxima leitura')

    msgs, rest = rawmidi.split_sysex(b'\xf0\x7e\x48')
    check(msgs == [] and rest == b'\xf0\x7e\x48', 'sem F7, nada sai e o começo é guardado')

    msgs, rest = rawmidi.split_sysex(b'\x01\x02\x03')
    check(msgs == [] and rest == b'', 'lixo sem F0 não se acumula')

    msgs, rest = rawmidi.split_sysex(b'\xf0\x7e\x48\x01')
    msgs2, rest2 = rawmidi.split_sysex(rest + b'\xf7')
    check(msgs == [] and msgs2 == [b'\xf0\x7e\x48\x01\xf7'] and rest2 == b'',
          'uma mensagem partida entre duas leituras é remontada')


def test_cards():
    cards = rawmidi.parse_cards(CARDS)
    check([c for c, _, _ in cards] == [0, 2, 3], 'parse_cards: os três cartões de /proc/asound/cards')
    check('Matribox II PRO' in cards[2][2] and 'Sonicake' in cards[2][2],
          'parse_cards: a segunda linha do cartão entra na descrição')

    card, ident, desc = rawmidi.pick_card(cards)
    check(card == 3 and ident == 'PRO' and 'Matribox' in desc,
          'pick_card: acha o pedal pelos nomes conhecidos')

    card, _, _ = rawmidi.pick_card(cards, want='2')
    check(card == 2, 'pick_card: um número de cartão basta')

    card, _, _ = rawmidi.pick_card(cards, want='U20')
    check(card == 2, 'pick_card: um pedaço do id do cartão basta')

    try:
        rawmidi.pick_card(cards, want='nada-a-ver')
        check(False, 'pick_card: um nome que não existe é recusado')
    except RuntimeError as e:
        check('nada-a-ver' in str(e) and 'Matribox' in str(e),
              'pick_card: um nome que não existe é recusado: %s' % e)

    check(rawmidi.device_from_cards(CARDS, want='hw:2,0,0') == 'hw:2,0,0',
          'device_from_cards: hw: explícito volta como está')
    check(rawmidi.device_from_cards(CARDS) == 'hw:3,0,0',
          'device_from_cards: sem nome, escolhe o cartão do pedal')


def test_port_backend():
    """o Port do htmidi no Linux é o rawmidi.Port do Marcos: escolhe a porta pelo nome e abre o hw: dela"""
    class FakeLib:
        def __init__(self):
            self.opened = []
        def snd_rawmidi_open(self, hin, hout, dev, mode):
            self.opened.append((dev, mode))
            return 0
        def snd_rawmidi_params_sizeof(self):
            return 8
        def snd_rawmidi_params_current(self, h, p):
            return 0
        def snd_rawmidi_params_set_buffer_size(self, h, p, n):
            return 0
        def snd_rawmidi_params(self, h, p):
            return 0
        def snd_rawmidi_close(self, h):
            return 0

    orig_list, orig_asound = rawmidi.list_ports, rawmidi._asound
    try:
        rawmidi.list_ports = lambda: (['Matribox II PRO (hw:2,0)', 'USB PHY 2.0 (hw:10,0)'],
                                      ['Matribox II PRO (hw:2,0)', 'USB PHY 2.0 (hw:10,0)'])
        fake = FakeLib()
        rawmidi._asound = lambda: fake
        p = rawmidi.Port()
        check(p.name == 'Matribox II PRO (hw:2,0)' and fake.opened == [(b'hw:2,0', rawmidi.NONBLOCK)],
              'Port: escolhe o pedal e abre o hw: dele (%s)' % p.name)
        p.close()
        p = rawmidi.Port('USB PHY')
        check(p.name == 'USB PHY 2.0 (hw:10,0)', 'Port: um pedaço do nome escolhe a porta (%s)' % p.name)
        p.close()
        check(htmidi.Port is rawmidi.Port, 'htmidi.Port é o rawmidi.Port no Linux')
    finally:
        rawmidi.list_ports, rawmidi._asound = orig_list, orig_asound


def test_busy_open():
    """a porta ocupada (o Studio aberto segurando o pedal) tem de falhar na hora, não travar no open"""
    class FakeLib:
        def __init__(self, busy=False):
            self.lib, self.busy = self, busy
            self.modes, self.nonblock, self.closed = [], [], []

        def snd_rawmidi_open(self, hin, hout, dev, mode):
            self.modes.append(mode)
            return -errno.EBUSY if self.busy else 0

        def snd_rawmidi_nonblock(self, handle, value):
            self.nonblock.append(value)
            return 0

        def snd_rawmidi_close(self, handle):
            self.closed.append(handle)
            return 0

        def error(self, code):
            return errno.errorcode.get(-code, str(-code))

    orig_lib, orig_resolve = rawmidi._Lib, rawmidi.resolve
    try:
        fake = FakeLib(busy=True)
        rawmidi._Lib = lambda: fake
        rawmidi.resolve = lambda want=None: ('hw:2,0,0', 'Matribox II PRO')
        try:
            rawmidi.RawMidi()
            check(False, 'RawMidi: porta ocupada falha na hora')
        except RuntimeError as e:
            check('porta em uso' in str(e), 'RawMidi: porta ocupada falha na hora: %s' % e)
        check(fake.modes == [rawmidi.SND_RAWMIDI_NONBLOCK],
              'RawMidi: abre em NONBLOCK, sem esperar a porta ficar livre')

        fake = FakeLib()
        rawmidi._Lib = lambda: fake
        port = rawmidi.RawMidi()
        check(fake.nonblock == [1],
              'RawMidi: a leitura fica não bloqueante (nada de travar no receive) (%s)' % fake.nonblock)
        import ctypes
        port._hin, port._hout = ctypes.c_void_p(1), ctypes.c_void_p(2)
        port.close()
        check(len(fake.closed) == 2, 'RawMidi: close libera as duas metades')
    finally:
        rawmidi._Lib, rawmidi.resolve = orig_lib, orig_resolve


def test_write_all():
    calls = []

    def write(part):
        calls.append(len(part))
        return -errno.EAGAIN if len(calls) < 3 else len(part)

    got = rawmidi.write_all(write, b'x' * 10, sleep=lambda _: None)
    check(got == 10 and len(calls) == 3, 'write_all: EAGAIN espera e tenta de novo')

    try:
        rawmidi.write_all(lambda p: -errno.EIO, b'x', sleep=lambda _: None)
        check(False, 'write_all: um erro real é levantado')
    except RuntimeError as e:
        check('EIO' in str(e) or 'Input/output' in str(e),
              'write_all: um erro real é levantado: %s' % e)

    try:
        rawmidi.write_all(lambda p: -errno.EAGAIN, b'x', sleep=lambda _: None, timeout=0.0)
        check(False, 'write_all: um dispositivo que nunca drena dá timeout')
    except RuntimeError as e:
        check('timeout' in str(e).lower(), 'write_all: um dispositivo que nunca drena dá timeout: %s' % e)

    try:
        rawmidi.write_all(lambda p: -errno.ENODEV, b'x', sleep=lambda _: None)
        check(False, 'write_all: um dispositivo que sumiu é um PortGone, não um erro de escrita qualquer')
    except rawmidi.PortGone as e:
        check('ENODEV' in str(e), 'write_all: ENODEV vira PortGone: %s' % e)


def test_gone():
    """O handle de um dispositivo que sumiu (ENODEV/ENXIO): o transporte avisa com PortGone, e não com um erro
    de escrita qualquer — é isso que faz o Studio largar a porta e abrir de novo em vez de repetir o erro."""
    import ctypes

    class FakeLib:
        def __init__(self, code):
            self.lib, self.code = self, code

        def snd_rawmidi_open(self, hin, hout, dev, mode):
            return 0

        def snd_rawmidi_nonblock(self, handle, value):
            return 0

        def snd_rawmidi_close(self, handle):
            return 0

        def snd_rawmidi_read(self, handle, buf, n):
            return self.code

        def snd_rawmidi_write(self, handle, buf, n):
            return self.code

        def error(self, code):
            return errno.errorcode.get(-code, str(-code))

    orig_lib, orig_resolve = rawmidi._Lib, rawmidi.resolve
    try:
        rawmidi._Lib = lambda: FakeLib(-errno.ENODEV)
        rawmidi.resolve = lambda want=None: ('hw:2,0,0', 'Matribox II PRO')
        port = rawmidi.RawMidi()
        port._hin = ctypes.c_void_p(1)              # o open falso deixa os handles nulos: dá um handle vivo
        port._hout = ctypes.c_void_p(2)
        for what, call in (('send', lambda: port.send(b'\xf0\x7e\x48\x01\xf7')), ('receive', port.receive)):
            try:
                call()
                check(False, 'RawMidi %s: um dispositivo que sumiu levanta PortGone' % what)
            except rawmidi.PortGone as e:
                check(isinstance(e, htmidi.PortError) and 'ENODEV' in str(e),
                      'RawMidi %s: ENODEV vira PortGone, um PortError: %s' % (what, e))
    finally:
        rawmidi._Lib, rawmidi.resolve = orig_lib, orig_resolve


def main():
    test_split_sysex()
    test_cards()
    test_busy_open()
    test_write_all()
    test_gone()
    test_port_backend()
    test_port_names_and_port()
    print('%d failed' % failed)
    return 1 if failed else 0




def test_port_names_and_port():
    """o lado do Marcos: nomes por /dev/snd/midiC*D*, o Port com buffer grande e o gap depois de cada mensagem"""
    CARDS_M = """ 0 [PCH            ]: HDA-Intel - HDA Intel PCH
                      HDA Intel PCH at 0xfbf10000 irq 55
 2 [PRO            ]: USB-Audio - Matribox II PRO
                      Sonicake Matribox II PRO at usb-0000:04:00.3-1, high speed
10 [U20            ]: USB-Audio - USB PHY 2.0
                      Jieli Technology USB PHY 2.0 at usb-0000:00:14.0-3, high speed
"""
    check(rawmidi.port_names(CARDS_M, ['/dev/snd/midiC10D0', '/dev/snd/midiC2D0']) ==
          ['Matribox II PRO (hw:2,0)', 'USB PHY 2.0 (hw:10,0)'], 'port_names: só os cartões com MIDI, pelo número')
    check(rawmidi.port_names('', []) == [], 'port_names: sem cartão, nada')
    A, B = b'\xf0\x7e\x01\xf7', b'\xf0\x21\x25\xf7'
    check(rawmidi.split_sysex(b'\x90\x40\x7f' + A + b'\xf8' + B) == ([A, B], b''), 'split_sysex: o que não é SysEx cai fora')
    check(rawmidi.split_sysex(A + B[:2]) == ([A], B[:2]), 'split_sysex: mensagem ainda chegando fica guardada')
    check(rawmidi.split_sysex(B[:2] + B[2:]) == ([B], b''), 'split_sysex: e é completada na próxima leitura')
    check(rawmidi.split_sysex(b'\xf0\x01' + A) == ([A], b''), 'split_sysex: mensagem cortada não estraga a próxima')
    check(rawmidi.split_sysex(b'\x01\x02') == ([], b''), 'split_sysex: ruído não acumula')
    check(rawmidi.split_sysex(A[:2] + b'\xf8' + A[2:] + B[:1] + b'\xf8\xfe' + B[1:3]) == ([A], B[:3]),
          'split_sysex: o clock do pedal no meio da mensagem é tirado')

    class Lib:
        """libasound do rawmidi: `answers` é o que cada write devolve"""
        def __init__(self, answers):
            self.answers, self.sent = list(answers), b''

        def snd_rawmidi_write(self, _h, data, _n):
            r = self.answers.pop(0)
            self.sent += data[:max(r, 0)]
            return r

        def snd_rawmidi_drain(self, _h):
            return 0

        def snd_rawmidi_read(self, _h, _buf, _n):
            return -errno.ENODEV

    def port(*answers):
        p = rawmidi.Port.__new__(rawmidi.Port)
        p.lib, p.hin, p.hout, p.partial, p.buf = Lib(answers), 1, 1, b'', bytearray(4)
        return p

    pauses = []
    orig_time = rawmidi.time
    rawmidi.time = type('Time', (), dict(monotonic=staticmethod(lambda: 0), sleep=staticmethod(pauses.append)))
    try:
        p = port(4, 4)
        p.send(A)
        p.gap = 0                                       # como o fastupdate faz para os dados
        p.send(A)
        check(pauses == [rawmidi.GAP], 'Port: pausa depois de uma mensagem, nenhuma durante o fast update')
        p = port(2, -errno.EAGAIN, 2)
        p.send(A)
        check(p.lib.sent == A, 'Port: buffer cheio, o resto vai depois')
        for what, call in (('write', lambda: port(-errno.ENODEV).send(A)), ('read', lambda: port().receive())):
            try:
                call()
                check(False, 'pedal sumiu num %s' % what)
            except rawmidi.PortError as e:
                check('ENODEV' in str(e), 'pedal sumiu num %s: PortError' % what)
    finally:
        rawmidi.time = orig_time
    check(rawmidi.INPUT > 2 * 240 * 19, 'o buffer de entrada segura a maior resposta, a lista de presets')

if __name__ == '__main__':
    sys.exit(main())
