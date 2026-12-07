package com.pedrocamargo.waveod.core.protocol

import java.util.Base64
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Test

class FavoriteCodecTest {
    private fun resource(name: String): ByteArray =
        checkNotNull(FavoriteCodecTest::class.java.getResourceAsStream("/golden/$name")) { "$name missing" }.readBytes()

    @Test fun theRecordAndTheFileMatchThePythonGolden() {
        val g = Json.parseToJsonElement(resource("favorite.json").toString(Charsets.UTF_8)).jsonObject
        val rec = Base64.getDecoder().decode(g["record_b64"]!!.jsonPrimitive.content)
        val f = FavoriteCodec.decode(rec)
        assertEquals("Lead A", f.name)
        assertEquals(true, f.default)
        assertEquals(4, f.menu)
        assertEquals(7, f.index)
        assertEquals(0x57040007L, f.id)
        assertEquals(2, f.knobs.size)
        assertEquals(1.5f, f.knobs[0].value)
        assertEquals("Gain", f.knobs[0].param)
        assertArrayEquals(rec, FavoriteCodec.encode(f))
        val file = Base64.getDecoder().decode(g["file_b64"]!!.jsonPrimitive.content)
        assertEquals(listOf(f), FavoriteCodec.readFile(file))
        assertEquals(listOf(f), FavoriteCodec.readFile(FavoriteCodec.fileBytes(listOf(f))))
    }
}
