package com.pedrocamargo.waveod.core.transport

/** One complete SysEx packet in, one out (the pedal's USB MIDI frames); implementations serialise access. */
interface Transport {
    val name: String
    fun send(packet: ByteArray)

    /** the next complete SysEx packet, or null after [timeoutMs]; timeout 0 drains and never blocks in tests */
    fun receive(timeoutMs: Long): ByteArray?
    fun close()
}
