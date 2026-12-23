package com.pedrocamargo.waveod.core.protocol

import kotlinx.serialization.json.buildJsonObject
import kotlinx.serialization.json.put
import kotlinx.serialization.json.putJsonObject
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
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

    @Test fun theVolumesCardHasTheJacksAndMasterTarget() {
        val card = GlobalSet.CARDS.first { it.id == "volumes" }
        assertEquals(listOf("vol_return", "vol_out_l", "vol_out_r", "vol_send", "master_out"),
            card.rows.map { it.name })
        val master = card.rows.first { it.name == "master_out" }.ctl as GlobalSet.Ctl.Picker
        assertEquals(listOf(4, 0, 1, 2, 3), master.options.map { it.first })
        val settings = buildJsonObject { putJsonObject("master_out") { put("value", 1) } }
        assertEquals("L", GlobalSet.text(settings, card.rows.first { it.name == "master_out" }))
    }

    @Test fun anOutputAtTheKnobsLevelTakesNoChangeHere() {
        assertTrue(GlobalSet.knobOnly("vol_out_l", 1))
        assertTrue(GlobalSet.knobOnly("vol_out_r", 2))
        assertTrue(GlobalSet.knobOnly("vol_send", 3))
        assertTrue(GlobalSet.knobOnly("vol_out_l", 4))
        assertTrue(GlobalSet.knobOnly("vol_out_r", 4))
        assertTrue(!GlobalSet.knobOnly("vol_return", 4))
        assertTrue(!GlobalSet.knobOnly("vol_out_l", 0))
        assertTrue(!GlobalSet.knobOnly("vol_out_l", null))
    }
}
