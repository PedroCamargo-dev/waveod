package com.pedrocamargo.waveod.app.bridge

import com.pedrocamargo.waveod.core.link.LinkStatus
import com.pedrocamargo.waveod.core.protocol.CatalogItem
import com.pedrocamargo.waveod.core.protocol.EditResult
import com.pedrocamargo.waveod.core.protocol.Param
import com.pedrocamargo.waveod.core.protocol.PresetEntry
import com.pedrocamargo.waveod.core.protocol.Rig
import com.pedrocamargo.waveod.core.protocol.Route
import com.pedrocamargo.waveod.core.protocol.Scene
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive
import org.junit.Assert.assertEquals
import org.junit.Assert.assertThrows
import org.junit.Assert.assertTrue
import org.junit.Test

private val TestJson = Json { ignoreUnknownKeys = true; encodeDefaults = true }

private class FakeSettings : Settings {
    private var prefs = "{}"
    private var lang = "en"
    override fun prefsJson() = prefs
    override fun setPrefsJson(changesJson: String) { prefs = changesJson }
    override fun language() = lang
    override fun setLanguage(code: String) { lang = code }
}

private class FakeBackend : Backend {
    var lastEdit: List<Any?>? = null
    override fun status() = LinkStatus("starting")
    override fun retry() {}
    override fun hello() = Hello(false)
    override fun rig() = Rig(1, 0, 0, false, 50, 120, Route(0, 1, 4, List(6) { 50 }),
        Scene(0, false, List(4) { "C" }), "X", emptyList(), emptyList())
    override fun block(slot: Int) = emptyList<Param>()
    override fun catalog(menu: Int) = emptyList<CatalogItem>()
    override fun edit(op: Int, a: Int, b: Int, c: Int, value: Float, text: String?): EditResult {
        lastEdit = listOf(op, a, b, c, value, text)
        return EditResult(0, 1)
    }
    override fun presets() = emptyList<PresetEntry>()
    override fun load(index: Int) {}
}

private fun router(backend: Backend = FakeBackend()) = MethodRouter(backend, FakeSettings(), TestJson)

class MethodRouterTest {
    @Test fun statusSerializesTheLinkStatus() {
        val out = TestJson.parseToJsonElement(router().route("status", "[]")).jsonObject
        assertEquals("starting", out["phase"]!!.jsonPrimitive.content)
        assertEquals("usb", out["transport"]!!.jsonPrimitive.content)
    }

    @Test fun editMapsArgumentsInOrder() {
        val b = FakeBackend()
        router(b).route("edit", "[0,1,2,3,12.5,\"x\"]")
        assertEquals(listOf(0, 1, 2, 3, 12.5f, "x"), b.lastEdit)
    }

    @Test fun unknownMethodIsAnError() {
        val e = assertThrows(IllegalArgumentException::class.java) { router().route("nope", "[]") }
        assertTrue(e.message!!.contains("nope"))
    }
}
