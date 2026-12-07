package com.pedrocamargo.waveod.core.protocol

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class DrumCodecTest {
    @Test fun rollCountsHitsAndWaits() {
        val rec = DrumCodec.record(
            bpm = 120, name = "Teste", once = false,
            events = intArrayOf(120, DrumCodec.HIT or (2 shl 8) or 100, 240, DrumCodec.HIT or (6 shl 8) or 80, DrumCodec.LOOP),
        )
        val r = DrumCodec.parse(rec)!!
        assertEquals("TESTE", r.name)
        assertEquals(5, r.events.size)
        val roll = DrumCodec.roll(r.events)
        assertEquals(2, roll.hits.size)
        assertEquals(360, roll.length)
        assertEquals(false, roll.once)
    }

    @Test fun brokenRecordsAreRefused() {
        assertNull(DrumCodec.parse(ByteArray(0)))
        assertNull(DrumCodec.parse(byteArrayOf(1, 0, 0, 0)))
    }

    @Test fun renameKeepsTheFlagsAndEvents() {
        val rec = DrumCodec.record(130, "Old", true, intArrayOf(10, DrumCodec.END))
        val renamed = DrumCodec.renamed(rec, "Novo")
        val r = DrumCodec.parse(renamed)!!
        assertEquals("NOVO", r.name)
        assertEquals(130, r.bpm)
        assertTrue(r.once)
        assertEquals(2, r.events.size)
    }
}
