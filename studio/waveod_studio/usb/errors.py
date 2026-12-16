"""The MIDI transport's errors, shared by the façade (htmidi) and every backend (rawmidi, CoreMIDI, winmm).

They live in this module, which imports nothing, because a backend cannot import htmidi back: htmidi is the
one that imports the backends, and a `from .htmidi import PortError` inside rawmidi would close the cycle.
htmidi re-exports both names, so the rest of the Studio keeps raising and catching htmidi.PortError.
"""


class PortError(RuntimeError):
    """the MIDI port itself failed (opening, sending): the pedal may be gone"""


class PortGone(PortError):
    """The device behind an open port vanished (ENODEV, ENXIO): that handle is dead even if the pedal comes back
    and /proc/asound/cards lists it again under the same name. The list says which cards exist now; it cannot
    say that an old handle still talks to one, so only the transport knows this — the app must drop and reopen.
    """
