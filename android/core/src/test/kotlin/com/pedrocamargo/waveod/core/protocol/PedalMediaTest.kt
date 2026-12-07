package com.pedrocamargo.waveod.core.protocol

import com.pedrocamargo.waveod.core.FakeTransport
import com.pedrocamargo.waveod.core.Golden
import kotlinx.serialization.json.Json
import org.junit.Assert.assertEquals
import org.junit.Test

class PedalMediaTest {
    @Test fun clonesMatchThePythonGolden() {
        val g = Golden.case("clones")
        assertEquals(g.decoded, Pedal(FakeTransport(g.packets)).clones())
    }

    @Test fun irNamesMatchThePythonGolden() {
        val g = Golden.case("ir_names")
        assertEquals(g.decoded, kotlinx.serialization.json.JsonArray(
            Pedal(FakeTransport(g.packets)).irNames().map { kotlinx.serialization.json.JsonPrimitive(it) }))
    }
}
