package com.pedrocamargo.waveod.core.protocol

import kotlinx.serialization.json.Json
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

class WvlibTest {
    private fun resource(name: String): ByteArray =
        checkNotNull(WvlibTest::class.java.getResourceAsStream("/golden/$name")) { "$name missing" }.readBytes()

    @Test fun describeMatchesThePythonDescriptor() {
        val elf = resource("stereo_util.elf")
        val want = Json.parseToJsonElement(resource("library.json").toString(Charsets.UTF_8)).jsonObject["module"]!!.jsonObject
        val m = Wvlib.describe(elf)
        assertEquals(want["id"]!!.jsonPrimitive.content.toLong(), m.id)
        assertEquals(want["menu"]!!.jsonPrimitive.content.toInt(), m.menu)
        assertEquals(want["name"]!!.jsonPrimitive.content, m.name)
        assertEquals(want["category"]!!.jsonPrimitive.content, m.category)
        assertEquals(want["state"]!!.jsonPrimitive.content.toLong(), m.state)
        assertEquals(want["buffer"]!!.jsonPrimitive.content.toLong(), m.buffer)
        val params = want["params"]!!.let { it as kotlinx.serialization.json.JsonArray }
        assertEquals(params.size, m.params.size)
        for (i in m.params.indices) {
            val p = params[i].jsonObject
            assertEquals(p["name"]!!.jsonPrimitive.content, m.params[i].name ?: "")
            assertEquals(p["knob"]!!.jsonPrimitive.content.toInt(), m.params[i].knob)
            assertEquals(p["min"]!!.jsonPrimitive.content.toFloat(), m.params[i].min, 0.0001f)
        }
    }

    @Test fun theLibraryParsesAndPacksBackTheSameImage() {
        val image = resource("library.bin")
        val lib = Wvlib.parse(image)
        assertEquals(1, lib.modules.size)
        assertEquals("Stereo Util", lib.modules[0].name)
        assertArrayEquals(image, lib.pack())
    }
}
