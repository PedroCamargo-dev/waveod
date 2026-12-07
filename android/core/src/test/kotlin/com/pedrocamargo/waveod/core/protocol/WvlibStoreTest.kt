package com.pedrocamargo.waveod.core.protocol

import com.sun.net.httpserver.HttpServer
import java.net.InetSocketAddress
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.JsonArray
import kotlinx.serialization.json.JsonObject
import kotlinx.serialization.json.JsonPrimitive
import kotlinx.serialization.json.contentOrNull
import kotlinx.serialization.json.jsonObject
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertTrue
import org.junit.Test

class WvlibStoreTest {
    private fun fixture(name: String): ByteArray =
        checkNotNull(WvlibStoreTest::class.java.getResourceAsStream("/golden/$name")) { "$name missing" }.readBytes()

    @Test fun theListIsNormalisedLikeTheStudio() {
        val doc = Json.parseToJsonElement(
            """
            {"v":1,"total":3,"menus":{"DRV":12,"RVB":4,"bad":2,"XX":0},"items":[
              {"slug":"tri-od","name":" TRI-OD ","menu":"drv","fileName":"Tri-od.elf","fileSize":10172,
               "downloads":3,"rating":{"avg":5,"count":2},"author":{"handle":"pedro"},"description":"drive"},
              {"slug":"B1G","name":"bad slug","menu":"DRV"},
              {"slug":"ok-2","name":"Ok","menu":"RV","fileSize":-4}
            ]}
            """.trimIndent()
        )
        val out = WvlibStore.normalize(doc)
        assertEquals(1, out.jInt("v"))
        assertEquals(3, out.jInt("total"))                 // the API's total, not the number of usable items
        val items = out.jArr("items")
        assertEquals(2, items.size)                        // B1G has an invalid slug; ok-2 is usable
        assertTrue(items.none { it.jsonObject.jStr("slug") == "B1G" })
        assertEquals(0, items[1].jsonObject.jInt("fileSize"))   // a negative size becomes 0
        val it = items[0].jsonObject
        assertEquals("tri-od", it.jStr("slug"))
        assertEquals("TRI-OD", it.jStr("name"))
        assertEquals("DRV", it.jStr("menu"))
        assertEquals(10172, it.jInt("fileSize"))
        assertEquals(5.0, it.jDouble("ratingAvg"), 0.001)
        assertEquals("pedro", it.jStr("authorHandle"))
        val menus = out["menus"]!!.jsonObject
        assertEquals(setOf("DRV", "RVB", "BAD"), menus.keys)   // a tag is upper-cased and kept when it has items
    }

    @Test fun aBadAnswerIsRefused() {
        for (body in listOf("""{"v":2,"items":[]}""", """{"v":1}""", """[]""", """not json""")) {
            var failed = false
            try {
                WvlibStore.normalize(Json.parseToJsonElement(body))
            } catch (e: Exception) {
                failed = true
            }
            assertTrue(body, failed)
        }
    }

    @Test fun downloadUsesTheApiAndSaysWhatWentWrong() {
        val elf = fixture("stereo_util.elf")
        val server = HttpServer.create(InetSocketAddress("127.0.0.1", 0), 0)
        server.createContext("/api/fx/stereo-util/download") { ex ->
            ex.sendResponseHeaders(200, elf.size.toLong())
            ex.responseBody.use { it.write(elf) }
        }
        server.createContext("/api/fx/gone/download") { ex ->
            ex.sendResponseHeaders(404, -1); ex.close()
        }
        server.start()
        try {
            val base = "http://127.0.0.1:${server.address.port}"
            assertNotNull(WvlibStore.download("stereo-util", base))
            var status = ""
            try {
                WvlibStore.download("gone", base)
            } catch (e: WvlibStore.StoreError) {
                status = e.message.orEmpty()
            }
            assertTrue(status, status.contains("404"))
            var slug = ""
            try {
                WvlibStore.download("../etc/passwd", base)
            } catch (e: WvlibStore.StoreError) {
                slug = e.message.orEmpty()
            }
            assertTrue(slug, slug.contains("inválido"))
        } finally {
            server.stop(0)
        }
    }

    @Test fun thePreviewReadsTheModuleDescriptor() {
        val view = WvlibStore.describe(fixture("stereo_util.elf"), "stereo-util", "Stereo-util.elf")
        assertEquals("", view.jStr("error"))
        assertEquals(0x570f0001L, view.jLong("id"))
        assertEquals("Stereo Util", view.jStr("name"))
        assertEquals(5, view.jInt("knobs"))
        assertEquals(5, view.jArr("params").size)
        val broken = WvlibStore.describe(byteArrayOf(1, 2, 3), "x", "x.elf")
        assertTrue(broken.jStr("error").isNotEmpty())
    }
}


private fun JsonObject.jStr(k: String): String = (this[k] as? JsonPrimitive)?.contentOrNull.orEmpty()
private fun JsonObject.jInt(k: String): Int = (this[k] as? JsonPrimitive)?.contentOrNull?.toIntOrNull() ?: 0
private fun JsonObject.jLong(k: String): Long = (this[k] as? JsonPrimitive)?.contentOrNull?.toLongOrNull() ?: 0L
private fun JsonObject.jDouble(k: String): Double = (this[k] as? JsonPrimitive)?.contentOrNull?.toDoubleOrNull() ?: 0.0
private fun JsonObject.jArr(k: String): JsonArray = (this[k] as? JsonArray) ?: JsonArray(emptyList())
