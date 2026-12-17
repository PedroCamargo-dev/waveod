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

from .errors import PortGone                       # o dispositivo sumiu no meio do uso: o handle está morto

PORT_HINTS = ('matribox', 'qme', 'sonicake')
CARDS = '/proc/asound/cards'
SND_RAWMIDI_NONBLOCK = 0x0002                   # alsa/rawmidi.h: open without waiting for a busy device
GONE = (-errno.ENODEV, -errno.ENXIO)            # ALSA: o cartão do handle sumiu (desconectado, reset)


# ---------------------------------------------------------------- fluxo de bytes -> SysEx
def split_sysex(data):
    """Separa um fluxo de bytes MIDI nas mensagens SysEx completas.

    Devolve ``(mensagens, resto)``. O ``resto`` é o começo de uma mensagem que ainda não chegou inteira
    (ou nada). Bytes que não pertencem a um SysEx (notas, clock, lixo) são descartados, e um F0 novo
    recomeça a mensagem — o pedal só manda SysEx, mas a porta pode ter outros clientes.
    """
    data = bytes(data)
    msgs, start = [], 0
    while True:
        end = data.find(0xF7, start)
        if end < 0:
            break
        begin = data.rfind(0xF0, start, end)
        if begin >= 0:
            msgs.append(data[begin:end + 1])
        start = end + 1
    rest = data[start:]
    if 0xF7 not in rest:
        begin = rest.rfind(0xF0)
        rest = rest[begin:] if begin >= 0 else b''
    return msgs, rest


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


def list_ports():
    """As portas MIDI do sistema, no mesmo formato do restante do htmidi (entrada, saída).

    O rawmidi é bidirecional, então a mesma lista serve para os dois lados. O nome inclui o ``hw:`` para
    o ``Port`` saber exatamente o que abrir e para o watcher do Studio reconhecer a porta que ele mesmo abriu.
    """
    try:
        with open(CARDS, encoding='ascii', errors='replace') as f:
            cards = parse_cards(f.read())
    except OSError:
        return [], []
    midi = _midi_cards()
    names = ['%s (hw:%d,0,0)' % (desc, card) for card, _, desc in cards
             if not midi or card in midi]
    return names, names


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
