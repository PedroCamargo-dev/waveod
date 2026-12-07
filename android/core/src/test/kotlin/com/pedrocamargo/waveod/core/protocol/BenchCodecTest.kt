package com.pedrocamargo.waveod.core.protocol

import kotlinx.serialization.json.Json
import kotlinx.serialization.json.double
import kotlinx.serialization.json.int
import kotlinx.serialization.json.jsonArray
import kotlinx.serialization.json.jsonPrimitive
import org.junit.Assert.assertEquals
import org.junit.Test

class BenchCodecTest {
    private fun resource(name: String): ByteArray =
        checkNotNull(BenchCodecTest::class.java.getResourceAsStream("/golden/$name")) { "$name missing" }.readBytes()

    @Test fun aBenchAnswerMatchesThePythonGolden() {
        val want = Json.parseToJsonElement(resource("bench.json").toString(Charsets.UTF_8))
        val got = BenchCodec.bench(resource("bench.bin"))
        assertEquals(want, got)
        assertEquals("deadbeef", got["crc"]!!.jsonPrimitive.content)
        assertEquals(600_000_000, got["core_hz"]!!.jsonPrimitive.int)
        assertEquals(870748.2993197279, got["budget"]!!.jsonPrimitive.double, 0.0001)
        assertEquals(3, got["cycles"]!!.jsonArray.size)
    }

    @Test fun theCyclesOfABlockFollowTheCoreClock() {
        assertEquals(0.0, BenchCodec.blockCycles(0), 0.0)
        assertEquals(600_000_000.0 * 64 / 44100, BenchCodec.blockCycles(600_000_000), 0.0001)
    }
}
