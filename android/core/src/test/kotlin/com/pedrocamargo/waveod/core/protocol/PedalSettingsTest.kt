package com.pedrocamargo.waveod.core.protocol

import com.pedrocamargo.waveod.core.FakeTransport
import com.pedrocamargo.waveod.core.Golden
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.buildJsonObject
import kotlinx.serialization.json.put
import org.junit.Assert.assertEquals
import org.junit.Test

class PedalSettingsTest {
    @Test fun settingsMatchThePythonGolden() {
        val g = Golden.case("settings")
        assertEquals(g.decoded, Json.parseToJsonElement(Pedal(FakeTransport(g.packets)).settings().toString()))
    }

    @Test fun setSettingsMatchesThePythonGolden() {
        val g = Golden.case("settings_put")
        val out = Pedal(FakeTransport(g.packets)).setSettings(buildJsonObject { put("tuner_mute", 1) })
        assertEquals(g.decoded, Json.parseToJsonElement(out.toString()))
    }
}
