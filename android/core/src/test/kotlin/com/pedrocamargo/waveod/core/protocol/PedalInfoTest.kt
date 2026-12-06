package com.pedrocamargo.waveod.core.protocol

import com.pedrocamargo.waveod.core.FakeTransport
import com.pedrocamargo.waveod.core.Golden
import com.pedrocamargo.waveod.core.transport.Transport
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.encodeToJsonElement
import org.junit.Assert.assertEquals
import org.junit.Test

class PedalInfoTest {
    @Test fun infoMatchesThePythonGolden() {
        val g = Golden.case("info")
        assertEquals(g.decoded, Json.encodeToJsonElement(Pedal(FakeTransport(g.packets)).info()))
    }

    @Test fun presetsMatchThePythonGolden() {
        val g = Golden.case("presets")
        assertEquals(g.decoded, Json.encodeToJsonElement(Pedal(FakeTransport(g.packets)).presets()))
    }

    @Test fun infoRetriesOnceLikeThePythonBackend() {
        val g = Golden.case("info")
        val queue = ArrayDeque(g.packets)
        var sends = 0
        val t = object : Transport {
            override val name = "flaky"
            override fun send(packet: ByteArray) { sends++ }
            override fun receive(timeoutMs: Long): ByteArray? =
                if (timeoutMs == 0L || sends == 1) null else queue.removeFirstOrNull()
            override fun close() {}
        }
        assertEquals(g.decoded, Json.encodeToJsonElement(Pedal(t, timeoutMs = 10).info()))
        assertEquals(2, sends)
    }
}
