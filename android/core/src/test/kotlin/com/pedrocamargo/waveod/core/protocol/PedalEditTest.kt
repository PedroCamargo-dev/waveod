package com.pedrocamargo.waveod.core.protocol

import com.pedrocamargo.waveod.core.FakeTransport
import com.pedrocamargo.waveod.core.Golden
import com.pedrocamargo.waveod.core.transport.Sysex
import java.nio.ByteBuffer
import java.nio.ByteOrder
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.encodeToJsonElement
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Test

class PedalEditTest {
    @Test fun editParamMatchesThePythonGoldenAndTheSentPackets() {
        val g = Golden.case("edit_param")
        val t = FakeTransport(g.packets)
        val out = Pedal(t).edit(0, 0, 0, 0, 12f)
        assertEquals(g.decoded, Json.encodeToJsonElement(out))
        assertEquals(g.requestPackets.size, t.sent.size)
        g.requestPackets.zip(t.sent).forEach { (want, got) -> assertArrayEquals(want, got) }
    }

    @Test fun editTextAppendsItsLengthAndUtf8() {
        val response = Sysex.packets(Sysex.message(Commands.EDIT, ByteArray(20) { 0 }))
        val t = FakeTransport(response)
        Pedal(t).edit(15, 1, 2, 3, 4f, "Olá")
        val name = "Olá".toByteArray()
        val payload = ByteBuffer.allocate(21 + name.size).order(ByteOrder.LITTLE_ENDIAN)
            .putInt(15).putInt(1).putInt(2).putInt(3).putFloat(4f).put(name.size.toByte()).put(name).array()
        val want = Sysex.packets(Sysex.message(Commands.EDIT, payload), Sysex.FLAG_REQ)
        assertEquals(want.size, t.sent.size)
        want.zip(t.sent).forEach { (a, b) -> assertArrayEquals(a, b) }
    }
}
