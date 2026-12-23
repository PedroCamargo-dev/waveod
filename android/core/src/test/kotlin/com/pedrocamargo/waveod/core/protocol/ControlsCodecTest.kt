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
        val got = Json.parseToJsonElement(ControlsCodec.tableViewExt(table).toString()).jsonObject
        val want = (g.decoded as kotlinx.serialization.json.JsonObject)["table"]!!.jsonObject
        assertEquals(want, got)
        assertEquals((g.decoded as kotlinx.serialization.json.JsonObject)["blocks"]!!.let {
            (it as kotlinx.serialization.json.JsonArray).size
        }, blocks.size)
    }

    @Test fun globalControlsMatchThePythonGolden() {
        val g = Golden.case("global_controls")
        val table = Pedal(FakeTransport(g.packets)).globalControls()
        assertEquals(g.decoded, Json.parseToJsonElement(ControlsCodec.tableViewExt(table).toString()))
    }

    @Test fun sceneColourRoundTripsThroughTheChunkAndTheTableJson() {
        val t = ControlsCodec.Table()
        t.colour[0] = 2; t.label[0] = "ABC"; t.keymode[0] = 0x11
        t.sceneColour[0] = 5; t.sceneColour[1] = 7
        val back = ControlsCodec.fromChunk(t.chunk())!!
        assertEquals(2, back.colour[0])
        assertEquals("ABC", back.label[0])
        assertEquals(0x11, back.keymode[0])
        assertEquals(5, back.sceneColour[0])
        assertEquals(7, back.sceneColour[1])
        val fromJson = ControlsCodec.tableFrom(ControlsCodec.tableViewExt(t)!!)
        assertEquals(5, fromJson.sceneColour[0])
        assertEquals(7, fromJson.sceneColour[1])
    }

    @Test fun secondFunctionFieldsSurviveTheChunkAndTheTableJson() {
        val t = ControlsCodec.Table()
        t.altColour[0] = 3; t.altSceneColour[0] = 6; t.altLabel[0] = "BOOST"
        val back = ControlsCodec.fromChunk(t.chunk())!!
        assertEquals(3, back.altColour[0])
        assertEquals(6, back.altSceneColour[0])
        assertEquals("BOOST", back.altLabel[0])
        val fromJson = ControlsCodec.tableFrom(ControlsCodec.tableViewExt(t)!!)
        assertEquals(3, fromJson.altColour[0])
        assertEquals(6, fromJson.altSceneColour[0])
        assertEquals("BOOST", fromJson.altLabel[0])
        assertEquals("BOOST", fromJson.copy().altLabel[0])
    }

    @Test fun presetModsMatchThePythonGolden() {
        val g = Golden.case("preset_mods0")
        val (_, data) = Pedal(FakeTransport(g.packets)).get(0)
        assertEquals(g.decoded, PresetCodec.decode(data).mods())
    }
}
