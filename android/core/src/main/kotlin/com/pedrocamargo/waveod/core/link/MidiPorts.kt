package com.pedrocamargo.waveod.core.link

import com.pedrocamargo.waveod.core.transport.Transport

class PortBusyException(message: String) : RuntimeException(message)

interface MidiPorts {
    fun listOutputs(): List<String>

    /** open the pedal's input/output pair; throws [PortBusyException] when another program holds it */
    fun open(name: String): Transport
}
