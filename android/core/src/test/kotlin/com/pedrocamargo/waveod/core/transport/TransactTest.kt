package com.pedrocamargo.waveod.core.transport

import com.pedrocamargo.waveod.core.FakeTransport
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertThrows
import org.junit.Test

class TransactTest {
    @Test fun transactReturnsTheWantedPayloadAndSendsTheRequest() {
        val t = FakeTransport()
        t.enqueue(*Sysex.packets(Sysex.message(0x1F000001, byteArrayOf(7, 8))).toTypedArray())
        assertArrayEquals(byteArrayOf(7, 8), transact(t, 0x1F000001, want = 0x1F000001, timeoutMs = 50))
        t.enqueue(*Sysex.packets(Sysex.message(0x1F000002), Sysex.FLAG_NAK).toTypedArray())
        assertThrows(IllegalStateException::class.java) {
            transact(t, 0x1F000002, want = 0x1F000002, timeoutMs = 50)
        }
    }

    @Test fun transactTimesOutWithNoAnswer() {
        assertThrows(TimeoutException::class.java) {
            transact(FakeTransport(), 0x1F000001, want = 0x1F000001, timeoutMs = 5)
        }
    }

    @Test fun transactWithoutWantOnlySends() {
        val t = FakeTransport()
        assertNull(transact(t, 0x1F000003, want = null, timeoutMs = 5))
        assertEquals(1, t.sent.size)
    }
}
