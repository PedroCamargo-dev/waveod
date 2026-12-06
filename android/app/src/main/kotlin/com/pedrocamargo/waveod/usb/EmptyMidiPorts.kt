package com.pedrocamargo.waveod.usb

import com.pedrocamargo.waveod.core.link.MidiPorts
import com.pedrocamargo.waveod.core.link.PortBusyException
import com.pedrocamargo.waveod.core.transport.Transport

/** Until the Android MIDI transport lands (next task): the app waits instead of crashing. */
class EmptyMidiPorts : MidiPorts {
    override fun listOutputs(): List<String> = emptyList()
    override fun open(name: String): Transport = throw PortBusyException("no MIDI transport yet")
}
