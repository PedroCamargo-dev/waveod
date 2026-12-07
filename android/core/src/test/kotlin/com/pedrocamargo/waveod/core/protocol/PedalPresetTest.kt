package com.pedrocamargo.waveod.core.protocol

import com.pedrocamargo.waveod.core.FakeTransport
import com.pedrocamargo.waveod.core.Golden
import java.util.Base64
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.jsonPrimitive
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Test

class PedalPresetTest {
    private fun record(case: String): ByteArray {
        val g = Golden.case(case)
        val b64 = (g.decoded as JsonObject)["data_b64"]!!.jsonPrimitive.content
        return Base64.getDecoder().decode(b64)
    }

    @Test fun getMatchesThePythonGolden() {
        val g = Golden.case("get0")
        val want = record("get0")
        val (origin, data) = Pedal(FakeTransport(g.packets)).get(0)
        assertEquals((g.decoded as JsonObject)["origin"]!!.jsonPrimitive.content.toInt(), origin)
        assertArrayEquals(want, data)
    }

    @Test fun presetViewMatchesThePythonGolden() {
        val g = Golden.case("preset_view0")
        assertEquals(g.decoded, Json.parseToJsonElement(Pedal(FakeTransport(g.packets)).presetView(0).toString()))
    }

    @Test fun codecRoundTripKeepsEveryChunk() {
        val data = record("get0")
        assertArrayEquals(data, PresetCodec.decode(data).encode())
    }

    @Test fun nameAndStyleAreReadAndWritten() {
        val p = PresetCodec.decode(record("get0"))
        val old = p.name
        p.name = "NOVO"
        p.style = "ROCK"
        val back = PresetCodec.decode(p.encode())
        assertEquals("NOVO", back.name)
        assertEquals("ROCK", back.style)
        assertEquals(old, PresetCodec.decode(record("get0")).name)
    }
}
