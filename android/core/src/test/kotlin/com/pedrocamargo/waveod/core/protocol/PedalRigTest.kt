package com.pedrocamargo.waveod.core.protocol

import com.pedrocamargo.waveod.core.FakeTransport
import com.pedrocamargo.waveod.core.Golden
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.encodeToJsonElement
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

class PedalRigTest {
    @Test fun rigMatchesThePythonGolden() {
        val g = Golden.case("rig")
        assertEquals(g.decoded, Json.encodeToJsonElement(Pedal(FakeTransport(g.packets)).rig()))
    }

    @Test fun blockMatchesThePythonGolden() {
        val g = Golden.case("block0")
        assertEquals(g.decoded, Json.encodeToJsonElement(Pedal(FakeTransport(g.packets)).block(0)))
    }

    @Test fun catalogMatchesThePythonGolden() {
        val g = Golden.case("catalog_drv")
        assertEquals(g.decoded, Json.encodeToJsonElement(Pedal(FakeTransport(g.packets)).catalog(3)))
    }

    @Test fun genBeyondIntMaxStaysPositive() {
        val r = Rig(gen = 0xFFFF_FFFFL, loads = 1, index = 0, dirty = false, volume = 50, tempo = 120,
            route = Route(0, 1, 4, List(6) { 50 }), scene = Scene(0, false, List(4) { "C" }),
            name = "X", order = emptyList(), blocks = emptyList())
        assertTrue(Json.encodeToJsonElement(r).toString().contains("4294967295"))
    }
}
