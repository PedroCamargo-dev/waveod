package com.pedrocamargo.waveod.core

import com.pedrocamargo.waveod.core.transport.Transport

class FakeTransport(vararg packets: ByteArray) : Transport {
    constructor(packets: List<ByteArray>) : this(*packets.toTypedArray())
    private val queue = ArrayDeque(packets.toList())
    val sent = mutableListOf<ByteArray>()

    fun enqueue(vararg more: ByteArray) { queue.addAll(more) }

    override val name = "fake"
    override fun send(packet: ByteArray) { sent += packet }

    override fun receive(timeoutMs: Long): ByteArray? =
        if (timeoutMs == 0L) null else queue.removeFirstOrNull()   // 0 = drain: do not eat the prepared answers

    override fun close() {}
}
