package com.pedrocamargo.waveod.core.transport

import com.pedrocamargo.waveod.core.Golden
import org.junit.Assert.assertArrayEquals
import org.junit.Test

class LzoTest {
    @Test fun emptyStoresTheLzoEndMarker() =
        assertArrayEquals(byteArrayOf(0x11, 0, 0), Lzo.store(ByteArray(0)))

    @Test fun shortStoresLiteralRuns() =
        assertArrayEquals(byteArrayOf(0x14) + "abc".toByteArray() + byteArrayOf(0x11, 0, 0),
            Lzo.store("abc".toByteArray()))

    @Test fun roundTripCoversRunBoundaries() {
        for (n in listOf(0, 1, 17, 18, 238, 239, 273, 4096)) {
            val data = ByteArray(n) { (it * 31).toByte() }
            assertArrayEquals("n=$n", data, Lzo.decompress(Lzo.store(data)))
        }
    }

    @Test fun realPedalStreamDecompresses() {
        val (packed, plain) = Golden.lzo()
        assertArrayEquals(plain, Lzo.decompress(packed))
    }

    @Test fun backReferencesCopyFromTheOutput() {
        // validated against htmidi.lzo1x_decompress: 15 "abcd", match (0x6C), end marker
        val packed = byteArrayOf(0x15, 0x61, 0x62, 0x63, 0x64, 0x6C, 0x00, 0x11, 0x00, 0x00)
        assertArrayEquals("abcdabcd".toByteArray(), Lzo.decompress(packed))
    }
}
