package com.pedrocamargo.waveod.core.protocol

import com.pedrocamargo.waveod.core.FakeTransport
import com.pedrocamargo.waveod.core.Golden
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.jsonObject
import org.junit.Assert.assertEquals
import org.junit.Test

class ControlsCodecTest {
    @Test fun describeMatchesThePythonGolden() {
        val g = Golden.case("describe0")
        val (table, blocks) = Pedal(FakeTransport(g.packets)).describe(0)
        val got = Json.parseToJsonElement(ControlsCodec.tableView(table).toString()).jsonObject
        val want = (g.decoded as kotlinx.serialization.json.JsonObject)["table"]!!.jsonObject
        assertEquals(want, got)
        assertEquals((g.decoded as kotlinx.serialization.json.JsonObject)["blocks"]!!.let {
            (it as kotlinx.serialization.json.JsonArray).size
        }, blocks.size)
    }

    @Test fun globalControlsMatchThePythonGolden() {
        val g = Golden.case("global_controls")
        val table = Pedal(FakeTransport(g.packets)).globalControls()
        assertEquals(g.decoded, Json.parseToJsonElement(ControlsCodec.tableView(table).toString()))
    }

    @Test fun presetModsMatchThePythonGolden() {
        val g = Golden.case("preset_mods0")
        val (_, data) = Pedal(FakeTransport(g.packets)).get(0)
        assertEquals(g.decoded, PresetCodec.decode(data).mods())
    }
}
