package com.pedrocamargo.waveod.core.protocol

import kotlinx.serialization.json.Json
import kotlinx.serialization.json.int
import kotlinx.serialization.json.jsonArray
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class FlashMapTest {
    private fun resource(name: String): ByteArray =
        checkNotNull(FlashMapTest::class.java.getResourceAsStream("/golden/$name")) { "$name missing" }.readBytes()

    /** the same recipe tools/android_golden.py used for flash_summary.json */
    private fun image(): ByteArray {
        val data = ByteArray(FlashMap.FLASH) { 0xFF.toByte() }
        FlashMap.AREAS.forEachIndexed { i, a ->
            val n = minOf(4096, a.end - a.start)
            for (k in 0 until n) data[a.start + k] = (0x10 + i).toByte()
            data[a.end - 1] = (0x20 + i).toByte()
        }
        return data
    }

    @Test fun areasMatchThePythonGolden() {
        val want = Json.parseToJsonElement(resource("flash_summary.json").toString(Charsets.UTF_8)).jsonArray
        val got = FlashMap.areas(image())
        assertEquals(want.size, got.size)
        for (i in want.indices) {
            val w = want[i].jsonObject
            assertEquals(w["name"]!!.jsonPrimitive.content, FlashMap.name(got[i].area.id))
            assertEquals(w["note"]!!.jsonPrimitive.content, FlashMap.note(got[i].area.id))
            assertEquals(w["start"]!!.jsonPrimitive.int, got[i].area.start)
            assertEquals(w["end"]!!.jsonPrimitive.int, got[i].area.end)
            assertEquals(w["used"]!!.jsonPrimitive.int, got[i].used)
            assertEquals(w["last"]!!.jsonPrimitive.int, got[i].last)
        }
        assertEquals(4097, got.first().used)
        assertEquals(0x020000 - 1, got.first().last)
    }

    @Test fun detailsNameTheLibraryLeftovers() {
        val d = FlashMap.details(image())
        assertEquals("py.area_lib_leftovers", d["wvlib"])
        assertNull("a synthetic image has no app image header", d["app"])
        assertNull(d["boot"])
        assertTrue(FlashMap.appEnd(image()) == FlashMap.APP_END)
    }

    @Test fun aBootloaderDumpIsNotAWholeFlash() {
        try {
            FlashMap.areas(ByteArray(FlashMap.BOOTLOADER))
            throw AssertionError("a 128 KB image must be refused")
        } catch (e: PedalError) {
            assertTrue(e.message!!.contains("8 MB"))
        }
    }
}
