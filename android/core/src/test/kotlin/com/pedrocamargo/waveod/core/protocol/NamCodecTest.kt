package com.pedrocamargo.waveod.core.protocol

import java.util.Base64
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

class NamCodecTest {
    private fun resource(name: String): ByteArray =
        checkNotNull(NamCodecTest::class.java.getResourceAsStream("/golden/$name")) { "$name missing" }.readBytes()

    @Test fun captureMatchesThePythonGolden() {
        val want = Json.parseToJsonElement(resource("nam_capture.json").toString(Charsets.UTF_8)).jsonObject
        val data = Base64.getDecoder().decode(want["data_b64"]!!.jsonPrimitive.content)
        val (got, info) = NamCodec.capture(resource("test.nam").toString(Charsets.UTF_8), nativeRate = false)
        assertArrayEquals(data, got)
        assertTrue(NamCodec.isCapture(got))
        assertEquals(1871, info.weights)
        assertEquals(48000.0, info.sampleRate, 0.001)
        assertEquals(true, info.rate48)
    }

    @Test fun aBrokenCaptureIsRefused() {
        val (data, _) = NamCodec.capture(resource("test.nam").toString(Charsets.UTF_8))
        val broken = data.copyOf()
        broken[HEADER_OFFSET] = (broken[HEADER_OFFSET].toInt() xor 1).toByte()
        assertEquals(false, NamCodec.isCapture(broken))
    }

    private companion object { const val HEADER_OFFSET = 0x88 }
}
