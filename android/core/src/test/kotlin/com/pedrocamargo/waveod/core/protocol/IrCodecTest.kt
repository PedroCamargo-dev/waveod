package com.pedrocamargo.waveod.core.protocol

import kotlinx.serialization.json.Json
import kotlinx.serialization.json.double
import kotlinx.serialization.json.jsonArray
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

class IrCodecTest {
    private fun resource(name: String): ByteArray =
        checkNotNull(IrCodecTest::class.java.getResourceAsStream("/golden/$name")) { "$name missing" }.readBytes()

    @Test fun convertMatchesThePythonGolden() {
        val want = Json.parseToJsonElement(resource("ir_capture.json").toString(Charsets.UTF_8)).jsonObject
        val (samples, info) = IrCodec.convert(resource("test-ir.wav"), false)
        val expected = want["samples"]!!.jsonArray.map { it.jsonPrimitive.double }
        assertEquals(1024, samples.size)
        for (i in samples.indices) assertEquals("sample $i", expected[i], samples[i], 0.000001)
        assertEquals(44100, info.rate)
        assertEquals(false, info.resampled)
        assertEquals(true, info.cut)
        assertEquals(0, info.clipped)
    }

    @Test fun anEmptyFileSystemHasNoSlots() {
        val slots = IrCodec.userSlots { _, n -> ByteArray(n) }
        assertEquals(20, slots.size)
        assertTrue(slots.all { it == null })
    }
}
