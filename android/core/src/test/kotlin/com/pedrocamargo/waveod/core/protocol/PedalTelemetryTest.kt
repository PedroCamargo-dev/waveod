package com.pedrocamargo.waveod.core.protocol

import com.pedrocamargo.waveod.core.FakeTransport
import com.pedrocamargo.waveod.core.Golden
import kotlinx.serialization.json.Json
import kotlinx.serialization.json.int
import kotlinx.serialization.json.jsonArray
import kotlinx.serialization.json.jsonObject
import kotlinx.serialization.json.jsonPrimitive
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

class PedalTelemetryTest {
    @Test fun latencyMatchesThePythonGolden() {
        val g = Golden.case("latency_get")
        val got = Pedal(FakeTransport(g.packets)).latencyResult()
        val want = g.decoded as kotlinx.serialization.json.JsonObject
        for ((k, v) in want) {
            if (k == "status_text") continue
            assertEquals(k, v, got[k])
        }
        // the Android port answers with the catalog's key; the page translates it
        assertTrue(got["status_text"]!!.jsonPrimitive.content.startsWith("py.lat"))
        assertEquals("py.lat_none", got["status_text"]!!.jsonPrimitive.content)
    }

    @Test fun profileMatchesThePythonGolden() {
        val g = Golden.case("profile")
        val got = Pedal(FakeTransport(g.packets)).profile(reset = true)
        assertEquals(g.decoded, Json.parseToJsonElement(got.toString()))
        assertTrue(got["slots"]!!.jsonArray.isNotEmpty())
    }

    @Test fun eqProfilesMatchThePythonGolden() {
        val g = Golden.case("eq_profiles")
        val got = Pedal(FakeTransport(g.packets)).eqProfiles()
        assertEquals(g.decoded, Json.parseToJsonElement(got.toString()))
    }

    @Test fun metersMatchThePythonGolden() {
        val g = Golden.case("meters")
        val got = Pedal(FakeTransport(g.packets)).meters()
        assertEquals(g.decoded, Json.parseToJsonElement(got.toString()))
    }

    @Test fun pedalInfoAddsThePlacesToInfo() {
        val info = Golden.case("info")
        val presets = Golden.case("presets")
        val t = FakeTransport(info.packets + presets.packets)
        val got = Pedal(t).pedalInfoView("Matribox II PRO")
        val i = info.decoded.jsonObject
        val list = presets.decoded.jsonArray
        val own = list.count { it.jsonObject["place"]!!.jsonPrimitive.int == 0 }
        val orig = list.count {
            it.jsonObject["place"]!!.jsonPrimitive.int == 1 && it.jsonObject["origin"]!!.jsonPrimitive.int != 2
        }
        assertEquals("Matribox II PRO", got["name"]!!.jsonPrimitive.content)
        assertEquals(i["version"], got["version"])
        assertEquals(i["protocol"], got["protocol"])
        assertEquals(i["presets"], got["presets"])
        assertEquals(i["active"], got["active"])
        assertEquals(i["modified"], got["modified"])
        assertEquals(i["store"], got["store"])
        assertEquals(own, got["own"]!!.jsonPrimitive.int)
        assertEquals(orig, got["original"]!!.jsonPrimitive.int)
        assertEquals(list.size - own - orig, got["vacant"]!!.jsonPrimitive.int)
    }
}
