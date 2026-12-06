package com.pedrocamargo.waveod.usb

import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

class SysexStreamTest {
    @Test fun streamJoinsASplitSysex() {
        val s = SysexStream()
        assertTrue(s.feed(byteArrayOf(0xF0.toByte(), 1, 2)).isEmpty())
        val out = s.feed(byteArrayOf(3, 0xF7.toByte()))
        assertEquals(1, out.size)
        assertEquals(listOf(0xF0, 1, 2, 3, 0xF7), out[0].map { it.toInt() and 0xFF })
    }

    @Test fun streamKeepsTwoMessagesApart() {
        val s = SysexStream()
        val out = s.feed(byteArrayOf(0xF0.toByte(), 1, 0xF7.toByte(), 0xF0.toByte(), 2, 0xF7.toByte()))
        assertEquals(2, out.size)
    }

    @Test fun bytesOutsideAMessageAreIgnored() {
        val s = SysexStream()
        assertTrue(s.feed(byteArrayOf(1, 2, 3)).isEmpty())
    }
}
