package com.pedrocamargo.waveod.core.transport

import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

class SysexTest {
    @Test fun emptyPayloadIsTwoLittleEndianInts() =
        assertArrayEquals(byteArrayOf(0x15, 0, 0, 0x1F, 0, 0, 0, 0), Sysex.message(0x1F000015))

    @Test fun aLongMessageSplitsAtOneHundredEightyFourBytes() {
        val pk = Sysex.packets(Sysex.message(0x1F000016, ByteArray(300) { 1 }))
        assertEquals(2, pk.size)
        assertEquals(-16, pk[0][0].toInt())          // 0xF0
        assertEquals(-9, pk[0].last().toInt())       // 0xF7
        assertEquals(0x38, pk[1][11].toInt())        // offset low  = 0xB8 & 0x7F
        assertEquals(0x01, pk[1][12].toInt())        // offset high = 0xB8 >> 7
    }

    @Test fun reassemblerJoinsPacketsAndIgnoresJunk() {
        val rx = Sysex.Reassembler()
        val msg = Sysex.message(0x1F000016, ByteArray(300) { 1 })
        val out = Sysex.packets(msg).mapNotNull { rx.feed(it) }
        assertEquals(1, out.size)
        assertEquals(0x1F000016, out[0].cmd)
        assertArrayEquals(ByteArray(300) { 1 }, out[0].payload)
        assertNull(rx.feed(byteArrayOf(1, 2, 3)))
    }

    @Test fun nakReportsItsOffset() {
        val rx = Sysex.Reassembler()
        val f = rx.feed(Sysex.packets(Sysex.message(0x1F000016), Sysex.FLAG_NAK)[0])
        assertEquals(Sysex.FLAG_NAK, f!!.flag)
        assertEquals(0, f.offset)
    }
}
