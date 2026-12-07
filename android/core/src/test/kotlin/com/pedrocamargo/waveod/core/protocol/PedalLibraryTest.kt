package com.pedrocamargo.waveod.core.protocol

import com.pedrocamargo.waveod.core.FakeTransport
import com.pedrocamargo.waveod.core.Golden
import kotlinx.serialization.json.Json
import org.junit.Assert.assertEquals
import org.junit.Test

class PedalLibraryTest {
    @Test fun libraryInfoMatchesThePythonGolden() {
        val g = Golden.case("lib_info")
        val want = g.decoded
        val got = Pedal(FakeTransport(g.packets)).libraryInfo()
        assertEquals(want, Json.parseToJsonElement(
            """{"offset":${got.offset},"capacity":${got.capacity},"total":${got.total},"crc":${got.crc}}"""))
    }

    @Test fun anEmptyLibraryHasNoModules() {
        val g = Golden.case("lib_info")
        val lib = Pedal(FakeTransport(g.packets)).library()
        assertEquals(0, lib.size)
    }
}
