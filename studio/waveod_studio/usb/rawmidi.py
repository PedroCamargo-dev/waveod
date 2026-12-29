# Transporte USB-MIDI do Linux pelo ALSA rawmidi, sem o sequenciador e sem python-rtmidi.
"""O pedal (QME-200) fala SysEx pela interface MIDI da USB. No Linux há dois caminhos para chegar nela:

  * o sequenciador ALSA (é o que o python-rtmidi usa): a porta aparece como cliente ``28:0`` e o kernel
    redireciona as mensagens; foi por ele que a gravação de firmware morria com NAK/reset no meio;
  * o rawmidi direto (``hw:3,0,0``): lê e escreve no dispositivo da própria placa, sem o sequenciador.

O updater oficial no Windows usa o WinMM de forma síncrona; o rawmidi é o equivalente mais próximo no Linux.
Este módulo abre o ``hw:`` com a libasound por ctypes (nenhuma dependência Python) e deixa a entrada em modo
não bloqueante; o laço de gravação chama ``receive()`` sem parar e é ele que drena as respostas.

Só a biblioteca padrão: ctypes, glob, re, time — mais os erros comuns do transporte (``.errors``), que ficam
num módulo sem dependências porque o ``htmidi`` é quem importa este aqui.
"""
import ctypes
import errno
import glob
import re
import time

from .errors import PortError, PortGone             # o dispositivo sumiu no meio do uso: o handle está morto
from ..i18n import tr
from .htmidi import _pick                         # noqa: F401  (o Port do Marcos escolhe a porta por ele)

PORT_HINTS = ('matribox', 'qme', 'sonicake')
CARDS = '/proc/asound/cards'
SND_RAWMIDI_NONBLOCK = 0x0002                   # alsa/rawmidi.h: open without waiting for a busy device
GONE = (-errno.ENODEV, -errno.ENXIO)            # ALSA: o cartão do handle sumiu (desconectado, reset)
NONBLOCK = 2                                    # SND_RAWMIDI_NONBLOCK: a port in use answers EBUSY, it does not wait
GAP = 0.002                                     # after a message: the bootloader drops one on the heels of another
SEND_S = 2.0
INPUT = 256 * 1024                              # ALSA's own 4 KB is less than one long answer (the preset list)
REAL_TIME = bytes(range(0xF8, 0x100))           # MIDI clock and the like: one byte, also in the middle of a SysEx
_lib = None


# ---------------------------------------------------------------- fluxo de bytes -> SysEx
def split_sysex(data):
    """(the whole SysEx messages in `data`, the start of one still arriving); anything else is dropped, also from
    inside a message: the pedal's clock (MIDI > Send clock) comes between any two bytes of an answer"""
    data = data.translate(None, REAL_TIME)
    msgs = re.findall(rb'\xf0[^\xf0\xf7]*\xf7', data)
    rest = data[data.rfind(b'\xf7') + 1:]
    at = rest.rfind(b'\xf0')
    return msgs, rest[at:] if at >= 0 else b''


def write_all(write, data, sleep=time.sleep, timeout=5.0):
    """Escreve todos os bytes, repetindo quando o rawmidi devolve -EAGAIN (buffer cheio).

    ``write(part)`` devolve quantos bytes aceitou ou um erro negativo do ALSA. O timeout evita um laço
    infinito se o dispositivo parar de drenar; devolve o total escrito. Um ``-ENODEV``/``-ENXIO`` (o
    dispositivo sumiu) vira ``PortGone``: quem chama precisa largar a porta e abrir de novo, não repetir.
    """
    data = bytes(data)
    off, t0 = 0, time.monotonic()
    while off < len(data):
        n = write(data[off:])
        if n in (-errno.EAGAIN, -errno.EWOULDBLOCK, -errno.EINTR):
            if time.monotonic() - t0 > timeout:
                raise RuntimeError('rawmidi: timeout ao escrever (o buffer não drenou)')
            sleep(0.001)
            continue
        if n in GONE:
            raise PortGone('rawmidi: o dispositivo sumiu (%s)' % errno.errorcode.get(-n, str(-n)))
        if n < 0:
            raise RuntimeError('rawmidi: falha ao escrever: %s' % errno.errorcode.get(-n, str(-n)))
        if n == 0:
            if time.monotonic() - t0 > timeout:
                raise RuntimeError('rawmidi: timeout ao escrever (sem progresso)')
            sleep(0.001)
            continue
        off += n
    return len(data)


# ---------------------------------------------------------------- /proc/asound/cards
def parse_cards(text):
    """``[(cartão, id, descrição)]`` a partir de /proc/asound/cards (a descrição junta as linhas seguintes)."""
    cards = []
    for line in text.splitlines():
        m = re.match(r'^\s*(\d+)\s+\[([^\]]*)\]:\s*(.*)$', line)
        if m:
            cards.append([int(m.group(1)), m.group(2).strip(), m.group(3).strip()])
        elif cards and line.strip():
            cards[-1][2] = (cards[-1][2] + ' ' + line.strip()).strip()
    return [tuple(c) for c in cards]


def pick_card(cards, want=None, midi_cards=None):
    """O cartão do pedal, pelo nome/id (ou por ``want``); exige exatamente um para não abrir o cartão errado."""
    pool = [c for c in cards if midi_cards is None or c[0] in midi_cards]
    if want is not None and str(want).isdigit():
        for card in pool:
            if card[0] == int(want):
                return card
        raise RuntimeError('rawmidi: o cartão %s não existe (cartões: %s)' % (
            want, ', '.join('%d %s' % (c[0], c[2]) for c in pool) or 'nenhum'))

    needle = str(want).lower() if want is not None else None
    hits = []
    for card in pool:
        text = ('%s %s' % (card[1], card[2])).lower()
        if (needle in text) if needle is not None else any(h in text for h in PORT_HINTS):
            hits.append(card)
    if len(hits) != 1:
        raise RuntimeError('rawmidi: porta do pedal não encontrada (%s); cartões: %s' % (
            want or '/'.join(PORT_HINTS),
            ', '.join('%d %s' % (c[0], c[2]) for c in pool) or 'nenhum'))
    return hits[0]


def _midi_cards():
    """Os cartões que têm um nó rawmidi em /dev/snd (o pedal, não a HDMI)."""
    cards = set()
    for path in glob.glob('/dev/snd/midiC*D*'):
        m = re.search(r'midiC(\d+)D', path)
        if m:
            cards.add(int(m.group(1)))
    return cards


def _device_from_parsed(cards, want=None, midi_cards=None):
    """``(dispositivo hw:, nome)`` para o cartão escolhido."""
    if want is not None and 'hw:' in str(want):
        m = re.search(r'hw:(\d+)(?:,(\d+))?(?:,(\d+))?', str(want))
        if not m:
            raise RuntimeError('rawmidi: dispositivo inválido: %s' % want)
        card, dev, sub = int(m.group(1)), int(m.group(2) or 0), int(m.group(3) or 0)
        desc = next((d for c, _, d in cards if c == card), str(want))
        return 'hw:%d,%d,%d' % (card, dev, sub), desc

    card, _, desc = pick_card(cards, want, midi_cards)
    return 'hw:%d,0,0' % card, desc


def device_from_cards(text, want=None, midi_cards=None):
    """Só o ``hw:`` — separado para testar a escolha sem abrir o ALSA."""
    return _device_from_parsed(parse_cards(text), want, midi_cards)[0]


def resolve(want=None):
    """``(hw:, nome)`` do pedal agora (relê /proc/asound/cards a cada chamada: a placa pode mudar de número)."""
    with open(CARDS, encoding='ascii', errors='replace') as f:
        cards = parse_cards(f.read())
    midi = _midi_cards() or None
    dev, desc = _device_from_parsed(cards, want, midi)
    return dev, '%s (%s)' % (desc, dev)


# ---------------------------------------------------------------- libasound
class _Lib:
    """Os poucos símbolos da libasound que o rawmidi precisa (carregados uma vez)."""
    _instance = None

    def __new__(cls):
        if cls._instance is None:
            self = super().__new__(cls)
            lib = ctypes.CDLL('libasound.so.2')
            lib.snd_rawmidi_open.argtypes = [ctypes.POINTER(ctypes.c_void_p),
                                             ctypes.POINTER(ctypes.c_void_p), ctypes.c_char_p, ctypes.c_int]
            lib.snd_rawmidi_open.restype = ctypes.c_int
            lib.snd_rawmidi_nonblock.argtypes = [ctypes.c_void_p, ctypes.c_int]
            lib.snd_rawmidi_nonblock.restype = ctypes.c_int
            lib.snd_rawmidi_read.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t]
            lib.snd_rawmidi_read.restype = ctypes.c_ssize_t
            lib.snd_rawmidi_write.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t]
            lib.snd_rawmidi_write.restype = ctypes.c_ssize_t
            lib.snd_rawmidi_close.argtypes = [ctypes.c_void_p]
            lib.snd_rawmidi_close.restype = ctypes.c_int
            lib.snd_strerror.argtypes = [ctypes.c_int]
            lib.snd_strerror.restype = ctypes.c_char_p
            self.lib = lib
            cls._instance = self
        return cls._instance

    def error(self, code):
        try:
            return self.lib.snd_strerror(code).decode('utf-8', 'replace')
        except Exception:                           # noqa: BLE001
            return 'erro %d' % code


class RawMidi:
    """SysEx in/out no ``hw:`` do pedal, sem o sequenciador ALSA.

    As duas direções ficam não bloqueantes (``snd_rawmidi_nonblock``): ``receive()`` só devolve o que já chegou,
    como o ``Port`` espera, e ``send()`` repete no ``EAGAIN`` (``write_all``) até a mensagem sair inteira —
    assim uma porta presa nunca trava o programa.
    """

    def __init__(self, want=None):
        self._lib = _Lib().lib
        self._want = want
        self._hin = ctypes.c_void_p()
        self._hout = ctypes.c_void_p()
        self._buf = ctypes.create_string_buffer(16384)
        self._partial = b''
        self._open()

    def _open(self):
        dev, name = resolve(self._want)
        # NONBLOCK at open: a port another program holds (the Studio, the original editor) answers -EBUSY at
        # once; opening blocking waits for it forever (seen 2026-11-27 with the Studio open). Both directions
        # stay non-blocking: input and output share one descriptor, so making the output blocking would make the
        # reads block too; send() retries on EAGAIN (write_all) and never stalls.
        r = self._lib.snd_rawmidi_open(ctypes.byref(self._hin), ctypes.byref(self._hout),
                                      dev.encode('ascii'), SND_RAWMIDI_NONBLOCK)
        if r < 0:
            if r == -errno.EBUSY:
                raise RuntimeError('rawmidi %s: porta em uso por outro programa (feche o Studio ou o editor '
                                   'original e tente de novo)' % dev)
            raise RuntimeError('rawmidi %s: %s' % (dev, _Lib().error(r)))
        r = self._lib.snd_rawmidi_nonblock(self._hin, 1)
        if r < 0:
            self._lib.snd_rawmidi_close(self._hin)
            self._lib.snd_rawmidi_close(self._hout)
            self._hin = self._hout = ctypes.c_void_p()
            raise RuntimeError('rawmidi %s: modo não bloqueante: %s' % (dev, _Lib().error(r)))
        self.name, self.device = name, dev

    def send(self, sysex):
        def write(part):
            chunk = ctypes.create_string_buffer(part, len(part))
            return self._lib.snd_rawmidi_write(self._hout, chunk, len(part))

        write_all(write, bytes(sysex))

    def receive(self):
        if not self._hin:
            return []
        while True:
            n = self._lib.snd_rawmidi_read(self._hin, self._buf, len(self._buf))
            if n in GONE:                           # o cartão sumiu: o handle morreu, mesmo que ele volte
                raise PortGone('rawmidi: o dispositivo sumiu (%s)' % errno.errorcode.get(-n, str(-n)))
            if n <= 0:                              # -EAGAIN quando não há nada
                break
            self._partial += self._buf.raw[:n]
        msgs, self._partial = split_sysex(self._partial)
        return msgs

    def close(self):
        if self._hin:
            self._lib.snd_rawmidi_close(self._hin)
            self._hin = ctypes.c_void_p()
        if self._hout:
            self._lib.snd_rawmidi_close(self._hout)
            self._hout = ctypes.c_void_p()
        self._partial = b''

    def reopen(self):
        """Fecha e reabre: o pedal pode ter reenumerado (e mudado de cartão) ao entrar no bootloader."""
        self.close()
        self._open()

    def __enter__(self):
        return self

    def __exit__(self, *a):
        self.close()


def _asound():
    global _lib
    if _lib is None:
        lib = ctypes.CDLL('libasound.so.2')
        vp, size = ctypes.c_void_p, ctypes.c_size_t
        lib.snd_rawmidi_open.argtypes = [ctypes.POINTER(vp), ctypes.POINTER(vp), ctypes.c_char_p, ctypes.c_int]
        lib.snd_rawmidi_read.argtypes = lib.snd_rawmidi_write.argtypes = [vp, vp, size]
        lib.snd_rawmidi_read.restype = lib.snd_rawmidi_write.restype = ctypes.c_ssize_t
        lib.snd_rawmidi_drain.argtypes = lib.snd_rawmidi_close.argtypes = [vp]
        lib.snd_rawmidi_params_sizeof.restype = size
        lib.snd_rawmidi_params_current.argtypes = lib.snd_rawmidi_params.argtypes = [vp, vp]
        lib.snd_rawmidi_params_set_buffer_size.argtypes = [vp, vp, size]
        _lib = lib
    return _lib


def port_names(cards, nodes):
    """'Matribox II PRO (hw:2,0)' for each MIDI device: the text of /proc/asound/cards, the paths /dev/snd/midiC*D*"""
    names = dict(re.findall(r'^ *(\d+) \[.*?\]: (.*)$', cards, re.M))
    found = sorted(tuple(map(int, m.groups())) for m in (re.search(r'midiC(\d+)D(\d+)$', n) for n in nodes) if m)
    return ['%s (hw:%d,%d)' % (names.get(str(c), '?').split(' - ', 1)[-1], c, d) for c, d in found]


def list_ports():
    try:
        with open('/proc/asound/cards', encoding='utf-8', errors='replace') as f:
            cards = f.read()
    except OSError:                             # no sound driver loaded
        return [], []
    names = port_names(cards, glob.glob('/dev/snd/midiC*D*'))
    return names, list(names)                   # a rawmidi device goes both ways



def _failed(call, code):
    return PortError(tr('py.midi_call_failed', call=call, code=errno.errorcode.get(-code, code)))


class Port:
    """SysEx in/out on the pedal's USB-MIDI port (ALSA rawmidi)"""

    gap = GAP                                   # 0 while the fast update sends its data: waveod needs no pause

    def __init__(self, want=None):
        self.hin = self.hout = None
        names = list_ports()[0]
        self.name = names[_pick(names, want)]
        self.partial = b''
        self.buf = ctypes.create_string_buffer(16384)
        self.lib = _asound()
        hin, hout = ctypes.c_void_p(), ctypes.c_void_p()
        device = re.search(r'\((hw:\d+,\d+)\)$', self.name).group(1)
        r = self.lib.snd_rawmidi_open(ctypes.byref(hin), ctypes.byref(hout), device.encode(), NONBLOCK)
        if r < 0:
            raise _failed('snd_rawmidi_open', r)
        self.hin, self.hout = hin, hout
        params = ctypes.create_string_buffer(self.lib.snd_rawmidi_params_sizeof())
        for call, args in (('snd_rawmidi_params_current', ()), ('snd_rawmidi_params_set_buffer_size', (INPUT,)),
                           ('snd_rawmidi_params', ())):
            r = getattr(self.lib, call)(hin, params, *args)
            if r < 0:
                self.close()
                raise _failed(call, r)

    def send(self, sysex):
        data, until = bytes(sysex), time.monotonic() + SEND_S
        while data:
            n = self.lib.snd_rawmidi_write(self.hout, data, len(data))
            if n > 0:
                data = data[n:]
            elif n in (0, -errno.EAGAIN, -errno.EINTR):     # its buffer is full
                if time.monotonic() > until:
                    raise PortError(tr('py.midi_send_timeout'))
                time.sleep(0.001)
            else:
                raise _failed('snd_rawmidi_write', n)
        r = self.lib.snd_rawmidi_drain(self.hout)           # on the wire before the pause
        if r < 0:
            raise _failed('snd_rawmidi_drain', r)
        if self.gap:
            time.sleep(self.gap)

    def receive(self):
        """complete SysEx messages received so far"""
        while True:
            n = self.lib.snd_rawmidi_read(self.hin, self.buf, len(self.buf))
            if n in (0, -errno.EAGAIN, -errno.EINTR):
                break
            if n < 0:                                       # ENODEV: unplugged, or restarting
                raise _failed('snd_rawmidi_read', n)
            self.partial += self.buf.raw[:n]
        msgs, self.partial = split_sysex(self.partial)
        return msgs

    def close(self):
        for h in (self.hin, self.hout):
            if h:
                self.lib.snd_rawmidi_close(h)
        self.hin = self.hout = None

    def __enter__(self):
        return self

    def __exit__(self, *a):
        self.close()
