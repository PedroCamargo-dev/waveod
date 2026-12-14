package com.pedrocamargo.waveod.core.protocol

import kotlinx.serialization.json.buildJsonObject
import kotlinx.serialization.json.put
import kotlinx.serialization.json.putJsonObject
import org.junit.Assert.assertEquals
import org.junit.Test

/** The tuner's display row offers the pedal's three views (TUNER_NEEDLE, TUNER_STROBE, TUNER_POLY). */
class GlobalSetTest {
    private val view = GlobalSet.CARDS.first { it.id == "tuner" }.rows.first { it.name == "tuner_strobe" }

    @Test fun theTunerViewOffersTheThreeOfThePedal() {
        assertEquals(GlobalSet.Ctl.Choice(listOf("Agulha", "Strobe", "Poly")), view.ctl)
    }

    @Test fun theTunerViewReadsPolyBack() {
        val settings = buildJsonObject {
            putJsonObject("tuner_strobe") { put("value", 2) }
        }
        assertEquals("Poly", GlobalSet.text(settings, view))
    }
}
