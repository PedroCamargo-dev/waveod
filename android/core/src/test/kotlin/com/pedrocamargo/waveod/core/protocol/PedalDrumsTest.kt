package com.pedrocamargo.waveod.core.protocol

import com.pedrocamargo.waveod.core.FakeTransport
import com.pedrocamargo.waveod.core.Golden
import java.util.Base64
import kotlinx.serialization.json.Json
import org.junit.Assert.assertEquals
import org.junit.Test

class PedalDrumsTest {
    @Test fun drumsMatchThePythonGolden() {
        val g = Golden.case("drums")
        assertEquals(g.decoded, Json.parseToJsonElement(Pedal(FakeTransport(g.packets)).drums().toString()))
    }

    @Test fun drumGetMatchesThePythonGolden() {
        val g = Golden.case("drum_get0")
        val want = (g.decoded as kotlinx.serialization.json.JsonObject)["record_b64"]!!
            .let { (it as kotlinx.serialization.json.JsonPrimitive).content }
        assertEquals(want, Base64.getEncoder().encodeToString(Pedal(FakeTransport(g.packets)).drumGet(0)))
    }
}
