package com.pedrocamargo.waveod.core.protocol

import java.util.Base64
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.int
import kotlinx.serialization.json.jsonArray
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Test

class DrumsMidiTest {
    private fun golden(): kotlinx.serialization.json.JsonObject =
        Json.parseToJsonElement(
            checkNotNull(DrumsMidiTest::class.java.getResourceAsStream("/golden/drums-midi.json")) { "missing" }
                .readBytes().toString(Charsets.UTF_8)
        ).jsonObject

    @Test fun theConversionMatchesThePythonGolden() {
        val g = golden()
        val midi = Base64.getDecoder().decode(g["midi_b64"]!!.jsonPrimitive.content)
        for (kit in listOf("acustico", "eletronico")) {
            val want = g[kit]!!.jsonObject
            val p = DrumsMidi.convert(midi, kit = kit)
            assertEquals(kit, want["bpm"]!!.jsonPrimitive.int, p.bpm)
            assertEquals(kit, want["bars"]!!.jsonPrimitive.int, p.bars)
            assertEquals(kit, want["beats"]!!.jsonPrimitive.content.toDouble(), p.beats, 1e-9)
            assertEquals(kit, want["hits"]!!.jsonPrimitive.int, p.hits)
            assertEquals(kit, want["cut"]!!.jsonPrimitive.int, p.cut)
            assertEquals(kit, want["name"]!!.jsonPrimitive.content, p.name)
            assertEquals(
                kit, want["events"]!!.jsonArray.map { it.jsonPrimitive.int }, p.events,
            )
            val rec = Base64.getDecoder().decode(g[kit + "_rec"]!!.jsonPrimitive.content)
            assertArrayEquals(rec, DrumsMidi.record(p))
        }
    }

    @Test fun aMidiWithoutDrumNotesSaysSo() {
        // only channel 1 with a piano note that is not in the bank
        val midi = Base64.getDecoder().decode(golden()["midi_b64"]!!.jsonPrimitive.content)
        val once = DrumsMidi.convert(midi, once = true)
        assertEquals(DrumsMidi.END, once.events.last())
        assertEquals(DrumsMidi.describe(mapOf(45 to 1)), DrumsMidi.describe(once.dropped))
    }
}
